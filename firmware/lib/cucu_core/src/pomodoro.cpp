#include "pomodoro.h"

#include <cstdio>

namespace cucu {

void Pomodoro::begin(Phase phase, uint32_t lengthMs) {
  phase_ = phase;
  lengthMs_ = leftMs_ = lengthMs;
}

void Pomodoro::start(int workMinutes, int restMinutes, uint32_t nowMs) {
  workMs_ = workMinutes * 60000u;
  restMs_ = restMinutes * 60000u;
  round_ = 1;
  paused_ = false;
  lastMs_ = nowMs;
  begin(Phase::Work, workMs_);
}

void Pomodoro::togglePause(uint32_t nowMs) {
  if (!active()) return;
  paused_ = !paused_;
  lastMs_ = nowMs;
}

Pomodoro::Event Pomodoro::update(uint32_t nowMs) {
  if (!active() || paused_) return Event::None;
  const uint32_t passed = nowMs - lastMs_;
  lastMs_ = nowMs;
  if (passed < leftMs_) {
    leftMs_ -= passed;
    return Event::None;
  }
  if (phase_ == Phase::Rest) {
    ++round_;
    begin(Phase::Work, workMs_);
    return Event::StartWork;
  }
  if (round_ >= ROUNDS) {
    stop();
    return Event::Finished;
  }
  begin(Phase::Rest, restMs_);
  return Event::StartRest;
}

std::string Pomodoro::timeLeft() const {
  const unsigned seconds = (leftMs_ + 999) / 1000;
  char text[16];
  snprintf(text, sizeof(text), "%02u:%02u", seconds / 60, seconds % 60);
  return text;
}

std::string Pomodoro::summary() const {
  return (paused_ ? "En pausa " : phase_ == Phase::Work ? "Trabajo " : "Descanso ") + timeLeft();
}

Frame Pomodoro::screen(const std::string& action) const {
  Frame frame;
  frame.put(0, 0, paused_ ? "En pausa" : phase_ == Phase::Work ? "Trabajo" : "Descanso");
  frame.right(0, std::to_string(round_) + "/" + std::to_string(ROUNDS));
  frame.center(1, timeLeft());
  const int done = lengthMs_ ? static_cast<int>(static_cast<uint64_t>(lengthMs_ - leftMs_) * LCD_COLS / lengthMs_) : 0;
  frame.putEncoded(2, 0, std::string(done, '\xFF') + std::string(LCD_COLS - done, '.'));  // 0xFF: bloque lleno
  frame.center(3, "< " + action + " >");
  return frame;
}

}  // namespace cucu
