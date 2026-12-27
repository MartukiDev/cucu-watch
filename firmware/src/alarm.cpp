#include "alarm.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>

#include "melodies.h"
#include "sound.h"

namespace alarm_clock {
namespace {

constexpr uint32_t UPDATE_MS = 200;
constexpr uint8_t DATA_VERSION = 4;  // subir cuando el reloj empiece a usar algo nuevo de `sync`

Preferences prefs;
SemaphoreHandle_t mutex;
cucu::Alarms alarms;
std::vector<cucu::Reminder> added;  // puestas aquí y aún no subidas
std::vector<cucu::Reminder> changed;  // prendidas o apagadas aquí y aún no subidas
std::vector<cucu::Reminder> removed;  // borradas aquí, y el servidor aún no lo sabe
uint32_t syncVersion = 0;
uint32_t serial = 0;

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

std::string readBytes(const char* key) {
  std::string bytes(prefs.isKey(key) ? prefs.getBytesLength(key) : 0, '\0');
  if (!bytes.empty()) prefs.getBytes(key, &bytes[0], bytes.size());
  return bytes;
}

bool save(const char* key, const std::vector<cucu::Reminder>& reminders, uint32_t version) {
  const std::string bytes = cucu::serialize(reminders, version);
  return prefs.putBytes(key, bytes.data(), bytes.size()) == bytes.size();
}

// El servidor aún no conoce estos cambios: su lista no los puede deshacer.
std::vector<cucu::Reminder> withLocal(std::vector<cucu::Reminder> reminders) {
  for (const cucu::Reminder& r : added) {
    const bool known = std::any_of(reminders.begin(), reminders.end(),
                                   [&](const cucu::Reminder& other) { return other.id == r.id; });
    if (!known) reminders.push_back(r);
  }
  reminders.erase(std::remove_if(reminders.begin(), reminders.end(), [](const cucu::Reminder& r) {
    return std::any_of(removed.begin(), removed.end(), [&](const cucu::Reminder& gone) { return gone.id == r.id; });
  }), reminders.end());
  for (cucu::Reminder& r : reminders) {
    for (const cucu::Reminder& c : changed) {
      if (c.id != r.id) continue;
      r.paused = c.paused;
      r.melody = c.melody;
      r.since = c.since;
      if (r.repeat == cucu::Repeat::Once && c.repeat == cucu::Repeat::Once) r.date = c.date;
    }
  }
  return reminders;
}

void saveSnoozed() { save("pospuestas", alarms.snoozed(), 0); }

void eraseId(std::vector<cucu::Reminder>& list, const std::string& id) {
  list.erase(std::remove_if(list.begin(), list.end(), [&](const cucu::Reminder& r) { return r.id == id; }), list.end());
}

void saveFired() {
  const auto& fired = alarms.fired();
  prefs.putBytes("sonaron", fired.data(), fired.size() * sizeof(fired[0]));
}

}  // namespace

void begin(bool resync) {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("alarmas", false);
  std::vector<cucu::Reminder> reminders;
  if (!cucu::deserialize(readBytes("lista"), reminders, syncVersion)) reminders.clear();
  uint32_t unused = 0;
  if (!cucu::deserialize(readBytes("nuevas"), added, unused)) added.clear();
  if (!cucu::deserialize(readBytes("cambios"), changed, unused)) changed.clear();
  if (!cucu::deserialize(readBytes("borradas"), removed, unused)) removed.clear();
  alarms.setReminders(withLocal(std::move(reminders)));
  std::vector<cucu::Reminder> snoozed;
  if (cucu::deserialize(readBytes("pospuestas"), snoozed, unused)) alarms.restoreSnoozed(std::move(snoozed));
  // Un firmware anterior ignoró parte de lo sincronizado (pausadas, respuestas, cuentas): hay que pedirlo.
  if (!prefs.isKey("datos") || prefs.getUChar("datos") != DATA_VERSION) {
    resync = true;
    prefs.putUChar("datos", DATA_VERSION);
  }
  if (resync) syncVersion = 0;
  const std::string bytes = readBytes("sonaron");
  std::vector<cucu::Alarms::Fired> fired(bytes.size() / sizeof(cucu::Alarms::Fired));
  memcpy(fired.data(), bytes.data(), fired.size() * sizeof(cucu::Alarms::Fired));
  alarms.restoreFired(std::move(fired));
  Serial.printf("Recordatorios guardados: %u\n", alarms.reminders().size());
}

void update() {
  static uint32_t last = 0;
  if (millis() - last < UPDATE_MS) return;
  last = millis();
  Lock lock;
  const bool wasRinging = alarms.state() == cucu::Alarms::State::Ringing;
  if (alarms.update(time(nullptr), millis())) {
    ++serial;
    sound::play(melodies::notesOf(alarms.current().melody), true, sound::Melody::Alarm);
    saveFired();
    saveSnoozed();
    Serial.println("Alarma sonando");
  } else if (wasRinging && alarms.state() != cucu::Alarms::State::Ringing) {
    sound::play(sound::Melody::None);
  }
}

Snapshot snapshot() {
  Lock lock;
  Snapshot copy;
  copy.state = alarms.state();
  copy.serial = serial;
  if (!copy.active()) return copy;
  const cucu::Reminder& reminder = alarms.current();
  copy.reminderId = reminder.id;
  copy.text = reminder.text;
  copy.hour = reminder.hour;
  copy.minute = reminder.minute;
  copy.elapsedMs = alarms.elapsed(millis());
  const time_t scheduled = alarms.scheduledAt();
  tm local;
  localtime_r(&scheduled, &local);
  char occurrence[24];
  strftime(occurrence, sizeof(occurrence), "%Y-%m-%dT%H:%M", &local);
  copy.occurrence = occurrence;
  return copy;
}

void silence() {
  Lock lock;
  if (alarms.state() != cucu::Alarms::State::Ringing) return;
  alarms.silence(millis());
  sound::play(sound::Melody::None);
}

time_t snooze() {
  Lock lock;
  const time_t until = alarms.snooze(time(nullptr));
  if (!until) return 0;
  sound::play(sound::Melody::None);
  saveSnoozed();
  return until;
}

void cancelSnooze(const std::string& id) {
  Lock lock;
  alarms.cancelSnooze(id);
  saveSnoozed();
}

time_t snoozedUntil(const std::string& id) {
  Lock lock;
  return alarms.snoozedUntil(id);
}

void dismiss() {
  Lock lock;
  if (alarms.state() == cucu::Alarms::State::Ringing) sound::play(sound::Melody::None);
  alarms.dismiss();
}

int secondsToNext(int limit) {
  Lock lock;
  return alarms.secondsToNext(time(nullptr), limit);
}

uint32_t version() {
  Lock lock;
  return syncVersion;
}

void sync(std::vector<cucu::Reminder> reminders, uint32_t version) {
  Lock lock;
  // Una que ya pasó no tiene sentido subirla.
  const time_t now = time(nullptr);
  added.erase(std::remove_if(added.begin(), added.end(), [&](const cucu::Reminder& r) {
    return r.repeat == cucu::Repeat::Once && cucu::wallClockToUtc(r.date, r.hour, r.minute) + 2 * cucu::LATE_LIMIT_S < now;
  }), added.end());
  reminders = withLocal(std::move(reminders));
  const bool wasRinging = alarms.state() == cucu::Alarms::State::Ringing;
  alarms.setReminders(std::move(reminders));
  syncVersion = version;
  if (wasRinging && alarms.state() != cucu::Alarms::State::Ringing) sound::play(sound::Melody::None);
  // Si no cabe, igual funcionan hasta el próximo reinicio, y ahí se piden de nuevo.
  if (!save("lista", alarms.reminders(), version))
    Serial.println("Recordatorios: no se pudieron guardar");
  Serial.printf("Recordatorios sincronizados: %u\n", alarms.reminders().size());
}

bool add(const cucu::Reminder& reminder) {
  Lock lock;
  if (alarms.reminders().size() >= MAX_REMINDERS) return false;
  added.push_back(reminder);
  if (!save("nuevas", added, 0)) {
    added.pop_back();
    save("nuevas", added, 0);
    return false;
  }
  alarms.setReminders(withLocal(alarms.reminders()));
  return true;
}

std::vector<cucu::Reminder> pendingUpload() {
  Lock lock;
  return added;
}

void uploaded(const std::string& id) {
  Lock lock;
  // Primero la lista: un corte de luz entre ambas no la pierde.
  if (!save("lista", alarms.reminders(), syncVersion)) return;
  added.erase(std::remove_if(added.begin(), added.end(), [&](const cucu::Reminder& r) { return r.id == id; }),
              added.end());
  save("nuevas", added, 0);
}

std::vector<cucu::Reminder> list() {
  Lock lock;
  return alarms.reminders();
}

bool change(const cucu::Reminder& reminder) {
  Lock lock;
  const auto same = [&](const cucu::Reminder& r) { return r.id == reminder.id; };
  if (std::none_of(alarms.reminders().begin(), alarms.reminders().end(), same)) return false;
  changed.erase(std::remove_if(changed.begin(), changed.end(), same), changed.end());
  changed.push_back(reminder);
  if (!save("cambios", changed, 0)) Serial.println("Alarma: no se pudo guardar el cambio");
  const bool wasRinging = alarms.state() == cucu::Alarms::State::Ringing;
  alarms.setReminders(withLocal(alarms.reminders()));
  if (wasRinging && alarms.state() != cucu::Alarms::State::Ringing) sound::play(sound::Melody::None);
  return true;
}

bool remove(const cucu::Reminder& reminder) {
  Lock lock;
  removed.push_back(reminder);
  if (!save("borradas", removed, 0)) {
    removed.pop_back();
    return false;
  }
  const bool wasRinging = alarms.state() == cucu::Alarms::State::Ringing;
  alarms.setReminders(withLocal(alarms.reminders()));
  if (wasRinging && alarms.state() != cucu::Alarms::State::Ringing) sound::play(sound::Melody::None);
  return true;
}

std::vector<cucu::Reminder> removalsToUpload() {
  Lock lock;
  return removed;
}

void removalUploaded(const std::string& id) {
  Lock lock;
  if (!save("lista", alarms.reminders(), syncVersion)) return;
  eraseId(added, id);
  eraseId(changed, id);
  save("nuevas", added, 0);
  save("cambios", changed, 0);
  eraseId(removed, id);
  save("borradas", removed, 0);
}

std::vector<cucu::Reminder> changesToUpload() {
  Lock lock;
  return changed;
}

void changeUploaded(const cucu::Reminder& sent) {
  Lock lock;
  if (!save("lista", alarms.reminders(), syncVersion)) return;
  // Si la volvieron a cambiar mientras se subía, ese cambio sigue pendiente.
  changed.erase(std::remove_if(changed.begin(), changed.end(), [&](const cucu::Reminder& r) {
    return r.id == sent.id && r.paused == sent.paused && r.since == sent.since && r.melody == sent.melody && r.date.day == sent.date.day;
  }), changed.end());
  save("cambios", changed, 0);
}

}  // namespace alarm_clock
