#pragma once
#include <cstdint>

#include "lcd_text.h"

namespace cucu {

// Trabajo y descanso, 4 rondas. Termina solo, para no sonar toda la noche si se olvida.
class Pomodoro {
 public:
  static constexpr int ROUNDS = 4;
  enum class Phase : uint8_t { Idle, Work, Rest };
  enum class Event : uint8_t { None, StartRest, StartWork, Finished };

  void start(int workMinutes, int restMinutes, uint32_t nowMs);
  void stop() { phase_ = Phase::Idle; }
  void togglePause(uint32_t nowMs);
  Event update(uint32_t nowMs);

  bool active() const { return phase_ != Phase::Idle; }
  bool paused() const { return paused_; }
  Phase phase() const { return phase_; }
  std::string summary() const;  // "Trabajo 24:59"
  Frame screen(const std::string& action) const;

 private:
  void begin(Phase phase, uint32_t lengthMs);
  std::string timeLeft() const;

  Phase phase_ = Phase::Idle;
  bool paused_ = false;
  int round_ = 0;
  uint32_t workMs_ = 0;
  uint32_t restMs_ = 0;
  uint32_t lengthMs_ = 0;
  uint32_t leftMs_ = 0;
  uint32_t lastMs_ = 0;
};

}  // namespace cucu
