#include "lists.h"

#include <algorithm>
#include <cstdio>

#include "knob.h"

namespace cucu {

namespace {
constexpr int VISIBLE = LCD_ROWS - 1;

bool sameDay(const Date& a, const Date& b) { return a.year == b.year && a.month == b.month && a.day == b.day; }

std::string describe(const Reminder& r, time_t nowUtc) {
  if (r.repeat == Repeat::Daily) return "Diaria";
  if (r.repeat == Repeat::Weekly) {
    std::string days = "LMXJVSD";
    for (int i = 0; i < 7; ++i)
      if (!(r.weekdays & (1 << i))) days[i] = '-';
    return days;
  }
  if (r.repeat == Repeat::Once && isOn(r, nowUtc)) {
    bool tomorrow = false;
    if (sameDay(r.date, nextDateFor(nowUtc, r.hour, r.minute, tomorrow))) return tomorrow ? "Mañana" : "Hoy";
  }
  char text[8];
  snprintf(text, sizeof(text), "%02u/%02u", static_cast<unsigned>(r.date.day) % 100,
           static_cast<unsigned>(r.date.month) % 100);
  return text;
}
}  // namespace

Frame listScreen(const std::string& title, const std::vector<Row>& rows, int selected) {
  Frame frame;
  const int size = rows.size();
  frame.put(0, 0, title);
  if (size > VISIBLE) frame.right(0, std::to_string(selected + 1) + "/" + std::to_string(size));
  const int first = std::max(0, std::min(selected - 1, size - VISIBLE));
  for (int i = 0; i < VISIBLE && first + i < size; ++i) {
    const Row& row = rows[first + i];
    if (first + i == selected) frame.put(i + 1, 0, ">");
    const size_t width = LCD_COLS - 2 - (row.value.empty() ? 0 : toLcd(row.value).size() + 1);
    frame.putEncoded(i + 1, 2, (toLcd(row.label) + row.text).substr(0, width));
    frame.right(i + 1, row.value);
  }
  return frame;
}

bool isOn(const Reminder& r, time_t nowUtc) {
  return !r.paused && (r.repeat != Repeat::Once || wallClockToUtc(r.date, r.hour, r.minute) > nowUtc);
}

Reminder toggled(Reminder r, time_t nowUtc) {
  if (isOn(r, nowUtc)) {
    r.paused = true;
    return r;
  }
  r.paused = false;
  r.since = nowUtc;
  bool tomorrow = false;
  if (!isOn(r, nowUtc)) r.date = nextDateFor(nowUtc, r.hour, r.minute, tomorrow);
  return r;
}

Row alarmRow(const Reminder& r, time_t nowUtc) {
  char time[8];
  snprintf(time, sizeof(time), "%02u:%02u ", static_cast<unsigned>(r.hour) % 24, static_cast<unsigned>(r.minute) % 60);
  return {time + (r.text.empty() ? describe(r, nowUtc) : ""), isOn(r, nowUtc) ? "Sí" : "No", r.text};
}

}  // namespace cucu
