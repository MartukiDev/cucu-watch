#include "input.h"

#include <Arduino.h>

#include "knob.h"
#include "pins.h"

namespace input {
namespace {
constexpr uint32_t DEBOUNCE_MS = 40;
constexpr uint32_t COUNTDOWN_AFTER_MS = 800;
constexpr uint32_t RESET_MS = 5000;
constexpr uint32_t LONG_PRESS_MS = 800;
constexpr uint32_t FAST_TURN_MS = 80;  // entre un clic y el siguiente

class Button {
 public:
  explicit Button(uint8_t pin) : pin_(pin) {}
  void begin() { pinMode(pin_, INPUT_PULLUP); }
  void poll(uint32_t now) {
    pressed = released = false;
    const bool raw = digitalRead(pin_) == LOW;
    if (raw != lastRaw_) {
      lastRaw_ = raw;
      changedAt_ = now;
    }
    if (raw == down || now - changedAt_ < DEBOUNCE_MS) return;
    down = raw;
    (down ? pressed : released) = true;
    if (down) since_ = now;
  }
  uint32_t held(uint32_t now) const { return now - since_; }

  bool down = false;
  bool pressed = false;   // recién
  bool released = false;  // recién

 private:
  uint8_t pin_;
  bool lastRaw_ = false;
  uint32_t changedAt_ = 0;
  uint32_t since_ = 0;
};

Button boot(PIN_BOOT_BUTTON);
Button knob(PIN_ENCODER_BUTTON);
bool resetDone = false;
bool longDone = false;

// El giro se lee por interrupciones: loop() es muy lento para no perder clics.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
cucu::Quadrature quadrature;
int clicks = 0;
bool fast = false;
uint32_t lastClickAt = 0;

void IRAM_ATTR onTurn() {
  portENTER_CRITICAL_ISR(&lock);
  const int click = quadrature.update(digitalRead(PIN_ENCODER_A), digitalRead(PIN_ENCODER_B));
  if (click) {
    const uint32_t now = millis();
    fast = now - lastClickAt < FAST_TURN_MS;
    lastClickAt = now;
    clicks += click;
  }
  portEXIT_CRITICAL_ISR(&lock);
}
}  // namespace

void begin() {
  boot.begin();
  knob.begin();
  pinMode(PIN_ENCODER_A, INPUT_PULLUP);
  pinMode(PIN_ENCODER_B, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_A), onTurn, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_B), onTurn, CHANGE);
}

State poll() {
  State state;
  const uint32_t now = millis();

  boot.poll(now);
  if (boot.pressed) resetDone = false;
  if (boot.released && boot.held(now) < COUNTDOWN_AFTER_MS) state.shortPress = true;
  if (boot.down && !resetDone) {
    const uint32_t held = boot.held(now);
    if (held >= RESET_MS) {
      resetDone = true;
      state.wifiReset = true;
    } else if (held >= COUNTDOWN_AFTER_MS) {
      state.secondsToWifiReset = (RESET_MS - held + 999) / 1000;
    }
  }

  knob.poll(now);
  if (knob.pressed) longDone = false;
  if (knob.down && !longDone && knob.held(now) >= LONG_PRESS_MS) longDone = state.knobLongPress = true;
  if (knob.released && !longDone) state.knobPress = true;

  portENTER_CRITICAL(&lock);
  state.turn = clicks;
  state.fastTurn = fast;
  clicks = 0;
  portEXIT_CRITICAL(&lock);
  return state;
}

}  // namespace input
