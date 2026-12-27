#include "countdown.h"

#include <algorithm>
#include <cstdio>

#include "knob.h"
#include "pages.h"
#include "screens.h"

namespace cucu {

namespace {
constexpr int ALERT_WINDOW_MIN = 5;
constexpr int NAME_ROWS = 2;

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

bool shouldAlert(const Countdown& c, const Date& today, int minute) {
  return c.alertMinute >= 0 && daysBetween(today, c.date) == 0 && minute >= c.alertMinute &&
         minute < c.alertMinute + ALERT_WINDOW_MIN;
}

Frame countdownScreen(const Countdown& countdown, const Date& today) {
  const int days = daysBetween(today, countdown.date);
  Frame frame;
  const Pages pages = paginate(countdown.name);
  for (int i = 0; !pages.empty() && i < std::min<int>(pages[0].size(), NAME_ROWS); ++i)
    frame.putEncoded(i, (LCD_COLS - pages[0][i].size()) / 2, pages[0][i]);
  frame.center(2, days == 0   ? "¡Es hoy! ♥"
                  : days == 1 ? "Falta 1 día"
                              : "Faltan " + std::to_string(days) + " días");
  frame.center(3, dayAndMonth(countdown.date.day, countdown.date.month));
  return frame;
}

std::string serialize(const std::vector<Countdown>& countdowns) {
  std::string text;
  for (const Countdown& c : countdowns) text += formatDate(c.date) + " " + std::to_string(c.alertMinute) + " " + c.name + "\n";
  return text;
}

std::vector<Countdown> parseCountdowns(const std::string& text) {
  std::vector<Countdown> countdowns;
  for (size_t start = 0, end; (end = text.find('\n', start)) != std::string::npos; start = end + 1) {
    const std::string line = text.substr(start, end - start);
    Countdown c;
    int nameAt = 0;
    if (!parseDate(line.c_str(), c.date) || sscanf(line.c_str(), "%*s %d %n", &c.alertMinute, &nameAt) != 1 || !nameAt) continue;
    c.name = line.substr(nameAt);
    countdowns.push_back(c);
  }
  return countdowns;
}

}  // namespace cucu
