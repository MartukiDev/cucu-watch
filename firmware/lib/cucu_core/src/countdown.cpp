#include "countdown.h"

#include <algorithm>

#include "knob.h"
#include "screens.h"

namespace cucu {

namespace {
constexpr size_t DATE_SIZE = 10;

// Días desde una época fija, en el calendario gregoriano. Sin zona horaria ni cambios de hora.
int dayNumber(const Date& d) {
  const int year = d.month <= 2 ? d.year - 1 : d.year;
  const int month = d.month <= 2 ? d.month + 9 : d.month - 3;  // marzo = 0
  return year * 365 + year / 4 - year / 100 + year / 400 + (month * 153 + 2) / 5 + d.day;
}
}  // namespace

int daysBetween(const Date& from, const Date& to) { return dayNumber(to) - dayNumber(from); }

std::vector<Countdown> upcoming(const std::vector<Countdown>& all, const Date& today) {
  std::vector<Countdown> next;
  for (const Countdown& c : all)
    if (next.size() < MAX_COUNTDOWNS && daysBetween(today, c.date) >= 0) next.push_back(c);
  return next;
}

Frame countdownScreen(const Countdown& countdown, const Date& today) {
  const int days = daysBetween(today, countdown.date);
  Frame frame;
  frame.putEncoded(0, (LCD_COLS - std::min<int>(countdown.name.size(), LCD_COLS)) / 2, countdown.name);
  frame.center(2, days == 0   ? "¡Es hoy! ♥"
                  : days == 1 ? "Falta 1 día"
                              : "Faltan " + std::to_string(days) + " días");
  frame.center(3, dayAndMonth(countdown.date.day, countdown.date.month));
  return frame;
}

std::string serialize(const std::vector<Countdown>& countdowns) {
  std::string text;
  for (const Countdown& c : countdowns) text += formatDate(c.date) + c.name + "\n";
  return text;
}

std::vector<Countdown> parseCountdowns(const std::string& text) {
  std::vector<Countdown> countdowns;
  for (size_t start = 0, end; (end = text.find('\n', start)) != std::string::npos; start = end + 1) {
    const std::string line = text.substr(start, end - start);
    Countdown c;
    if (line.size() <= DATE_SIZE || !parseDate(line.substr(0, DATE_SIZE).c_str(), c.date)) continue;
    c.name = line.substr(DATE_SIZE);
    countdowns.push_back(c);
  }
  return countdowns;
}

}  // namespace cucu
