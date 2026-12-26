#include "alarm.h"

#include <Arduino.h>
#include <Preferences.h>

#include "sound.h"

namespace alarm_clock {
namespace {

constexpr uint32_t UPDATE_MS = 200;

Preferences prefs;
SemaphoreHandle_t mutex;
cucu::Alarms alarms;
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

void saveFired() {
  const auto& fired = alarms.fired();
  prefs.putBytes("sonaron", fired.data(), fired.size() * sizeof(fired[0]));
}

}  // namespace

void begin(bool resync) {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("alarmas", false);
  std::vector<cucu::Reminder> reminders;
  if (cucu::deserialize(readBytes("lista"), reminders, syncVersion)) alarms.setReminders(std::move(reminders));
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
    sound::play(sound::Melody::Alarm);
    saveFired();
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

int secondsToNext(int limit) {
  Lock lock;
  return alarms.secondsToNext(time(nullptr), limit);
}

uint32_t version() {
  Lock lock;
  return syncVersion;
}

void sync(std::vector<cucu::Reminder> reminders, uint32_t version) {
  const std::string bytes = cucu::serialize(reminders, version);
  Lock lock;
  const bool wasRinging = alarms.state() == cucu::Alarms::State::Ringing;
  alarms.setReminders(std::move(reminders));
  syncVersion = version;
  if (wasRinging && alarms.state() != cucu::Alarms::State::Ringing) sound::play(sound::Melody::None);
  // Si no cabe, igual funcionan hasta el próximo reinicio, y ahí se piden de nuevo.
  if (prefs.putBytes("lista", bytes.data(), bytes.size()) != bytes.size())
    Serial.println("Recordatorios: no se pudieron guardar");
  Serial.printf("Recordatorios sincronizados: %u\n", alarms.reminders().size());
}

}  // namespace alarm_clock
