#pragma once
#include <cstdint>

namespace cucu {

enum class Screen : uint8_t { Clock, Weather, Message, Countdown };

constexpr uint32_t CLOCK_MS = 12000;
constexpr uint32_t WEATHER_MS = 6000;
constexpr uint32_t COUNTDOWN_MS = 6000;

// Reloj -> clima -> último mensaje -> cuentas regresivas. Salta lo que no está disponible.
class Rotation {
 public:
  Screen update(uint32_t nowMs, bool weather, uint32_t messageMs, int countdowns = 0) {
    if (!started_) restart(nowMs);
    const uint32_t length = duration(position_, weather, messageMs, countdowns);
    if (elapsed(nowMs) >= length) {
      const int next = find(1, weather, messageMs, countdowns);
      if (next != position_) go(next, nowMs);
    }
    return current();
  }

  // Con el encoder: a la pantalla siguiente o anterior que esté disponible.
  void step(int clicks, uint32_t nowMs, bool weather, uint32_t messageMs, int countdowns = 0) {
    go(find(clicks > 0 ? 1 : POSITIONS - 1, weather, messageMs, countdowns), nowMs);
  }

  void restart(uint32_t nowMs) {
    started_ = true;
    go(0, nowMs);
  }
  Screen current() const { return static_cast<Screen>(position_ < FIRST_COUNTDOWN ? position_ : FIRST_COUNTDOWN); }
  int countdown() const { return position_ - FIRST_COUNTDOWN; }  // cuál, si current() es Countdown
  uint32_t elapsed(uint32_t nowMs) const { return nowMs - since_; }

 private:
  static constexpr int FIRST_COUNTDOWN = 3;
  static constexpr int POSITIONS = FIRST_COUNTDOWN + 3;  // MAX_COUNTDOWNS

  static uint32_t duration(int position, bool weather, uint32_t messageMs, int countdowns) {  // 0: no disponible
    if (position == 0) return CLOCK_MS;
    if (position == 1) return weather ? WEATHER_MS : 0;
    if (position == 2) return messageMs;
    return position - FIRST_COUNTDOWN < countdowns ? COUNTDOWN_MS : 0;
  }
  int find(int direction, bool weather, uint32_t messageMs, int countdowns) const {
    int next = position_;
    do next = (next + direction) % POSITIONS; while (!duration(next, weather, messageMs, countdowns));
    return next;  // el reloj siempre está disponible
  }
  void go(int next, uint32_t nowMs) {
    position_ = next;
    since_ = nowMs;
  }
  int position_ = 0;
  uint32_t since_ = 0;
  bool started_ = false;
};

}  // namespace cucu
