#include "reminders.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cucu {

namespace {

constexpr char FORMAT = 1;
constexpr size_t MAX_TEXT = 200;

bool isLeap(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

// Días desde 1970-01-01 (calendario gregoriano).
int32_t daysFromEpoch(const Date& date) {
  const int y = date.year - (date.month <= 2);
  const int era = (y >= 0 ? y : y - 399) / 400;
  const int yoe = y - era * 400;
  const int doy = (153 * (date.month + (date.month > 2 ? -3 : 9)) + 2) / 5 + date.day - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

template <typename T>
void put(std::string& out, T value) {
  for (size_t i = 0; i < sizeof(T); ++i) out += static_cast<char>(value >> (8 * i));
}

struct Reader {
  const std::string& bytes;
  size_t at = 0;
  bool ok = true;
  template <typename T>
  T get() {
    if (at + sizeof(T) > bytes.size()) { ok = false; return 0; }
    T value = 0;
    for (size_t i = 0; i < sizeof(T); ++i)
      value = static_cast<T>(value | static_cast<T>(static_cast<uint8_t>(bytes[at++])) << (8 * i));
    return value;
  }
  std::string text() {
    const size_t size = get<uint8_t>();
    if (at + size > bytes.size()) { ok = false; return ""; }
    at += size;
    return bytes.substr(at - size, size);
  }
};

constexpr uint8_t MELODY_BIT = 8;  // el registro termina con la melodía
constexpr uint8_t PAUSED_BIT = 4;  // junto a la repetición: lo guardado antes se sigue leyendo

void putText(std::string& out, const std::string& text) {
  const size_t size = std::min(text.size(), MAX_TEXT);
  put<uint8_t>(out, size);
  out.append(text, 0, size);
}

}  // namespace

bool parseDate(const char* text, Date& out) {
  return sscanf(text, "%4d-%2d-%2d", &out.year, &out.month, &out.day) == 3 && out.month >= 1 && out.month <= 12 &&
         out.day >= 1 && out.day <= 31;
}

bool parseRepeat(const char* text, Repeat& out) {
  static const char* const NAMES[] = {"una_vez", "diaria", "semanal", "anual"};
  for (uint8_t i = 0; i < 4; ++i) {
    if (strcmp(text, NAMES[i]) == 0) {
      out = static_cast<Repeat>(i);
      return true;
    }
  }
  return false;
}

bool occursOn(const Reminder& reminder, const Date& date) {
  const int32_t day = daysFromEpoch(date);
  const int32_t first = daysFromEpoch(reminder.date);
  if (day < first) return false;
  switch (reminder.repeat) {
    case Repeat::Once: return day == first;
    case Repeat::Daily: return true;
    case Repeat::Weekly: return reminder.weekdays & (1 << ((day + 3) % 7));  // 1970-01-01 fue jueves
    case Repeat::Yearly: {
      const bool feb29 = reminder.date.month == 2 && reminder.date.day == 29 && !isLeap(date.year);
      return date.month == reminder.date.month && date.day == (feb29 ? 28 : reminder.date.day);
    }
  }
  return false;
}

time_t wallClockToUtc(const Date& date, int hour, int minute) {
  const time_t wall = static_cast<time_t>(daysFromEpoch(date)) * 86400 + hour * 3600 + minute * 60;
  for (int offset : {3, 4}) {  // verano primero: es la primera pasada de la hora repetida
    const time_t candidate = wall + offset * 3600;
    tm local;
    localtime_r(&candidate, &local);
    if (local.tm_mday == date.day && local.tm_hour == hour && local.tm_min == minute) return candidate;
  }
  return wall + 4 * 3600;
}

std::string serialize(const std::vector<Reminder>& reminders, uint32_t version) {
  std::string out(1, FORMAT);
  put(out, version);
  put<uint8_t>(out, reminders.size());
  for (const Reminder& r : reminders) {
    putText(out, r.id);
    putText(out, r.text);
    put<uint16_t>(out, r.date.year);
    put<uint8_t>(out, r.date.month);
    put<uint8_t>(out, r.date.day);
    put(out, r.hour);
    put(out, r.minute);
    put<uint8_t>(out, static_cast<uint8_t>(r.repeat) | (r.paused ? PAUSED_BIT : 0) | (r.melody ? MELODY_BIT : 0));
    put(out, r.weekdays);
    put(out, r.since);
    if (r.melody) put(out, r.melody);
  }
  return out;
}

bool deserialize(const std::string& bytes, std::vector<Reminder>& reminders, uint32_t& version) {
  Reader in{bytes};
  if (in.get<uint8_t>() != FORMAT) return false;
  const uint32_t storedVersion = in.get<uint32_t>();
  std::vector<Reminder> list(in.get<uint8_t>());
  for (Reminder& r : list) {
    r.id = in.text();
    r.text = in.text();
    r.date.year = in.get<uint16_t>();
    r.date.month = in.get<uint8_t>();
    r.date.day = in.get<uint8_t>();
    r.hour = in.get<uint8_t>();
    r.minute = in.get<uint8_t>();
    const uint8_t repeat = in.get<uint8_t>();
    r.repeat = static_cast<Repeat>(repeat & 3);
    r.paused = repeat & PAUSED_BIT;
    r.weekdays = in.get<uint8_t>();
    r.since = in.get<uint32_t>();
    if (repeat & MELODY_BIT) r.melody = in.get<uint32_t>();
  }
  if (!in.ok || in.at != bytes.size()) return false;
  reminders = std::move(list);
  version = storedVersion;
  return true;
}

}  // namespace cucu
