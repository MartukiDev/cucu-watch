#pragma once
#include <cstdint>
#include <ctime>
#include <string>

#include "lcd_text.h"
#include "reminders.h"

// Encoder: lectura del giro y las pulsaciones, y editor de horas.
namespace cucu {

// Cada clic pasa por 4 estados y termina con A y B en alto. Los rebotes van y vuelven, y se anulan.
class Quadrature {
 public:
  int update(bool a, bool b) {  // 1: un clic a la derecha, -1: a la izquierda
    static constexpr int8_t STEPS[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    const uint8_t next = (a ? 2 : 0) | (b ? 1 : 0);
    sum_ += STEPS[state_ << 2 | next];
    state_ = next;
    if (state_ != 3) return 0;
    const int click = sum_ >= 2 ? 1 : sum_ <= -2 ? -1 : 0;
    sum_ = 0;
    return click;
  }

 private:
  uint8_t state_ = 3;
  int8_t sum_ = 0;
};

// Junta pulsaciones seguidas. Entrega el total cuando ya no viene otra, o al llegar a 3.
class ClickCounter {
 public:
  static constexpr uint32_t GAP_MS = 500;  // 3 clics naturales vienen cada 420 a 470 ms
  void press(uint32_t nowMs) {
    ++count_;
    lastAt_ = nowMs;
  }
  bool pending() const { return count_ > 0; }
  int take(uint32_t nowMs) {  // 0: nada todavía
    if (count_ == 0 || (count_ < 3 && nowMs - lastAt_ < GAP_MS)) return 0;
    const int total = count_;
    count_ = 0;
    return total;
  }

 private:
  int count_ = 0;
  uint32_t lastAt_ = 0;
};

// Hora -> minutos -> repetición (solo en alarmas). Cada pulsación avanza.
class TimeEditor {
 public:
  void start(const char* title, int hour, int minute, bool askRepeat) {
    *this = TimeEditor();
    title_ = title;
    hour_ = hour;
    minute_ = minute;
    askRepeat_ = askRepeat;
  }
  void turn(int clicks, bool fast);  // rápido: los minutos avanzan de 5 en 5
  bool next();                       // true: terminó, hay que guardar
  Frame screen() const;
  int hour() const { return hour_; }
  int minute() const { return minute_; }
  bool daily() const { return daily_; }

 private:
  enum class Step : uint8_t { Hour, Minute, Repeat };
  Step step_ = Step::Hour;
  const char* title_ = "";
  bool askRepeat_ = false;
  int hour_ = 0;
  int minute_ = 0;
  bool daily_ = false;
};

// Hoy, o mañana si esa hora ya pasó.
Date nextDateFor(time_t nowUtc, int hour, int minute, bool& tomorrow);
std::string formatDate(const Date& date);  // "2026-12-26"

}  // namespace cucu
