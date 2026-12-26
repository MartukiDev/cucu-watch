#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>

namespace settings {
namespace {
constexpr const char* KEY = "v1";  // cambiar si cambia la estructura Settings
Preferences prefs;
SemaphoreHandle_t mutex;
cucu::Settings current;
}  // namespace

bool begin() {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("ajustes", false);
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
  current = next;
  prefs.putBytes(KEY, &next, sizeof(next));
  xSemaphoreGive(mutex);
}

}  // namespace settings
