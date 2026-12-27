#include "knob.h"

#include <cstdio>

namespace cucu {

namespace {
int wrap(int value, int size) { return ((value % size) + size) % size; }
std::string twoDigits(int value) {
  char text[4];
  snprintf(text, sizeof(text), "%02u", static_cast<unsigned>(value) % 100);
  return text;
}
}  // namespace

void TimeEditor::turn(int clicks, bool fast) {
  if (step_ == Step::Hour) hour_ = wrap(hour_ + clicks, 24);
  if (step_ == Step::Repeat && clicks % 2 != 0) daily_ = !daily_;
  if (step_ != Step::Minute) return;
  if (!fast) {
    minute_ = wrap(minute_ + clicks, 60);
  } else if (clicks > 0) {
    minute_ = wrap((minute_ / 5 + clicks) * 5, 60);
  } else {
    minute_ = wrap(((minute_ + 4) / 5 + clicks) * 5, 60);
  }
}

bool TimeEditor::next() {
  if (step_ == (askRepeat_ ? Step::Repeat : Step::Minute)) return true;
  step_ = step_ == Step::Hour ? Step::Minute : Step::Repeat;
  return false;
}

Frame TimeEditor::screen() const {
  Frame frame;
  const std::string hour = twoDigits(hour_), minute = twoDigits(minute_);
  const std::string repeat = daily_ ? "Todos los días" : "Una vez";
  const bool last = step_ == (askRepeat_ ? Step::Repeat : Step::Minute);
  frame.put(0, 0, title_);
  // Los dos puntos quedan siempre en la misma columna.
  frame.put(1, 6, (step_ == Step::Hour ? "[" + hour + "]" : " " + hour + " ") + ":" +
                      (step_ == Step::Minute ? "[" + minute + "]" : " " + minute + " "));
  if (askRepeat_) frame.center(2, step_ == Step::Repeat ? "[" + repeat + "]" : repeat);
  frame.put(3, 0, last ? "Presiona: guardar" : "Presiona: seguir");
  return frame;
}

Date nextDateFor(time_t nowUtc, int hour, int minute, bool& tomorrow) {
  tm local;
  localtime_r(&nowUtc, &local);
  tomorrow = hour * 60 + minute <= local.tm_hour * 60 + local.tm_min;
  if (tomorrow) {
    ++local.tm_mday;
    local.tm_hour = 12;  // lejos de los cambios de hora
    local.tm_isdst = -1;
    mktime(&local);
  }
  return {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
}

std::string formatDate(const Date& date) {
  char text[16];
  snprintf(text, sizeof(text), "%04u-%02u-%02u", static_cast<unsigned>(date.year) % 10000,
           static_cast<unsigned>(date.month) % 100, static_cast<unsigned>(date.day) % 100);
  return text;
}

}  // namespace cucu
