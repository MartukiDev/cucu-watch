#pragma once
#include <cstdint>

namespace cucu {

enum class Screen : uint8_t { Clock, Weather, Message };

constexpr uint32_t CLOCK_MS = 12000;
constexpr uint32_t WEATHER_MS = 6000;

// Reloj -> clima -> último mensaje. Salta lo que no está disponible.
class Rotation {
 public:
  Screen update(uint32_t nowMs, bool weather, uint32_t messageMs) {
    if (!started_) restart(nowMs);
    const uint32_t elapsed = nowMs - since_;
    switch (current_) {
      case Screen::Clock:
        if (elapsed >= CLOCK_MS && (weather || messageMs)) go(weather ? Screen::Weather : Screen::Message, nowMs);
        break;
      case Screen::Weather:
        if (!weather || elapsed >= WEATHER_MS) go(messageMs ? Screen::Message : Screen::Clock, nowMs);
        break;
      case Screen::Message:
        if (elapsed >= messageMs) go(Screen::Clock, nowMs);
        break;
    }
    return current_;
  }

  void restart(uint32_t nowMs) {
    started_ = true;
    go(Screen::Clock, nowMs);
  }
  uint32_t elapsed(uint32_t nowMs) const { return nowMs - since_; }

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
