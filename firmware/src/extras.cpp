#include "extras.h"

#include <Arduino.h>
#include <Preferences.h>

namespace extras {
namespace {
Preferences prefs;
SemaphoreHandle_t mutex;
std::vector<std::string> currentReplies;
std::vector<cucu::Countdown> currentCountdowns;

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

std::string load(const char* key) { return prefs.isKey(key) ? prefs.getString(key, "").c_str() : ""; }
// Llega con cada sincronización, aunque no cambie: no gasta la memoria.
void save(const char* key, const std::string& text) {
  if (load(key) != text) prefs.putString(key, text.c_str());
}
}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("extras", false);
  const std::string text = load("respuestas");
  for (size_t start = 0, end; (end = text.find('\n', start)) != std::string::npos; start = end + 1)
    currentReplies.push_back(text.substr(start, end - start));
  currentCountdowns = cucu::parseCountdowns(load("cuentas"));
}

std::vector<std::string> replies() {
  Lock lock;
  return currentReplies;
}

void setReplies(const std::vector<std::string>& next) {
  std::string text;
  for (const std::string& reply : next) text += reply + "\n";
  Lock lock;
  currentReplies = next;
  save("respuestas", text);
}

std::vector<cucu::Countdown> countdowns(const cucu::Date& today) {
  Lock lock;
  return cucu::upcoming(currentCountdowns, today);
}

void setCountdowns(const std::vector<cucu::Countdown>& next) {
  Lock lock;
  currentCountdowns = next;
  save("cuentas", cucu::serialize(next));
}

}  // namespace extras
