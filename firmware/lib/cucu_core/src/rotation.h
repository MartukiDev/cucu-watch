#pragma once
#include <cstdint>

namespace cucu {

enum class Screen : uint8_t { Clock, Weather };

constexpr uint32_t CLOCK_MS = 12000;
constexpr uint32_t WEATHER_MS = 6000;

class Rotation {
 public:
  // Llamar seguido. Salta el clima si no hay un dato vigente.
  Screen update(uint32_t nowMs, bool weatherAvailable) {
    if (!started_) {
      started_ = true;
      since_ = nowMs;
    }
    if (current_ == Screen::Weather && (!weatherAvailable || nowMs - since_ >= WEATHER_MS)) {
      go(Screen::Clock, nowMs);
    } else if (current_ == Screen::Clock && weatherAvailable && nowMs - since_ >= CLOCK_MS) {
      go(Screen::Weather, nowMs);
    }
    return current_;
  }

 private:
  void go(Screen next, uint32_t nowMs) {
    current_ = next;
    since_ = nowMs;
  }
  Screen current_ = Screen::Clock;
  uint32_t since_ = 0;
  bool started_ = false;
};

}  // namespace cucu
