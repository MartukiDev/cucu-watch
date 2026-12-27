#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>

namespace settings {
namespace {
constexpr const char* KEY = "v1";  // cambiar si cambia la estructura Settings
Preferences prefs;
SemaphoreHandle_t mutex;
cucu::Settings current;
uint8_t pendingFields = 0;
PomodoroMinutes minutes;    // solo la usa loop()
uint32_t changeSerial = 0;
bool silentNow = false;  // solo la usa loop()
}  // namespace

bool begin() {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("ajustes", false);
  silentNow = prefs.isKey("silencio") && prefs.getBool("silencio");
  pendingFields = prefs.isKey("cambios") ? prefs.getUChar("cambios") : 0;
  if (prefs.isKey("trabajo")) minutes.work = prefs.getUChar("trabajo", minutes.work);
  if (prefs.isKey("descanso")) minutes.rest = prefs.getUChar("descanso", minutes.rest);
  cucu::Settings stored;
  if (!prefs.isKey(KEY) || prefs.getBytes(KEY, &stored, sizeof(stored)) != sizeof(stored)) return false;
  current = stored;
  return true;
}

cucu::Settings get() {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const cucu::Settings copy = current;
  xSemaphoreGive(mutex);
  return copy;
}

void set(const cucu::Settings& next) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const cucu::Settings mine = current;
  current = next;
  if (pendingFields & NIGHT_START) current.nightStart = mine.nightStart;
  if (pendingFields & NIGHT_END) current.nightEnd = mine.nightEnd;
  if (pendingFields & NIGHT_DISPLAY_OFF) current.nightDisplayOff = mine.nightDisplayOff;
  if (pendingFields & MESSAGE_MELODY) current.messageMelody = mine.messageMelody;
  if (pendingFields & DISPLAY_ON) {
    current.displayOn = mine.displayOn;
    current.displayOnAt = mine.displayOnAt;
  }
  prefs.putBytes(KEY, &current, sizeof(current));
  xSemaphoreGive(mutex);
}

void change(const cucu::Settings& next, uint8_t fields) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  current = next;
  pendingFields |= fields;
  ++changeSerial;
  prefs.putBytes(KEY, &current, sizeof(current));
  prefs.putUChar("cambios", pendingFields);
  xSemaphoreGive(mutex);
}

Change pendingUpload() {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const Change copy{current, pendingFields, changeSerial};
  xSemaphoreGive(mutex);
  return copy;
}

void uploaded(uint32_t serial) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  if (serial == changeSerial) {
    pendingFields = 0;
    prefs.putUChar("cambios", 0);
  }
  xSemaphoreGive(mutex);
}

bool silent() { return silentNow; }

void setSilent(bool on) {
  silentNow = on;
  prefs.putBool("silencio", on);
}

PomodoroMinutes pomodoro() { return minutes; }

void setPomodoro(PomodoroMinutes next) {
  minutes = next;
  prefs.putUChar("trabajo", next.work);
  prefs.putUChar("descanso", next.rest);
}

}  // namespace settings
