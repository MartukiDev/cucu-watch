#include "input.h"

#include <Arduino.h>

#include "pins.h"

namespace input {
namespace {
constexpr uint32_t DEBOUNCE_MS = 40;
constexpr uint32_t COUNTDOWN_AFTER_MS = 800;
constexpr uint32_t RESET_MS = 5000;

bool stable = false;  // true = presionado
bool lastRaw = false;
bool resetDone = false;
uint32_t changedAt = 0;
uint32_t pressedAt = 0;
}  // namespace

void begin() { pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP); }

State poll() {
  State state;
  const uint32_t now = millis();
  const bool raw = digitalRead(PIN_BOOT_BUTTON) == LOW;
  if (raw != lastRaw) {
    lastRaw = raw;
    changedAt = now;
  }
  if (raw != stable && now - changedAt >= DEBOUNCE_MS) {
    stable = raw;
    if (stable) {
      pressedAt = now;
      resetDone = false;
    } else if (now - pressedAt < COUNTDOWN_AFTER_MS) {
      state.shortPress = true;
    }
  }
  if (stable && !resetDone) {
    const uint32_t held = now - pressedAt;
    if (held >= RESET_MS) {
      resetDone = true;
      state.wifiReset = true;
    } else if (held >= COUNTDOWN_AFTER_MS) {
      state.secondsToWifiReset = (RESET_MS - held + 999) / 1000;
    }
  }
  return state;
}

}  // namespace input
