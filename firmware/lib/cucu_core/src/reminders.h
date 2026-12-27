#pragma once
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace cucu {

struct Date {
  int year = 0;
  int month = 0;  // 1-12
  int day = 0;
};

enum class Repeat : uint8_t { Once, Daily, Weekly, Yearly };

struct Reminder {
  std::string id;    // UUID
  std::string text;  // códigos del LCD; vacío: alarma sin texto
  Date date;         // única fecha, o primera de la repetición
  uint8_t hour = 0;
  uint8_t minute = 0;
  Repeat repeat = Repeat::Once;
  uint8_t weekdays = 0;  // lunes = 1 ... domingo = 64
  bool paused = false;
  uint32_t melody = 0;   // melodyKey; 0: la original
  uint32_t since = 0;    // última edición (UTC): no suena por horarios anteriores
};

bool parseDate(const char* text, Date& out);      // "2026-12-26"
bool parseRepeat(const char* text, Repeat& out);  // valores de la base de datos
bool occursOn(const Reminder& reminder, const Date& date);

// Instante en que el reloj de pared marca esa hora. Si no existe por el cambio
// de hora, una hora después; si ocurre dos veces, la primera.
time_t wallClockToUtc(const Date& date, int hour, int minute);

// Formato compacto para la memoria no volátil.
std::string serialize(const std::vector<Reminder>& reminders, uint32_t version);
bool deserialize(const std::string& bytes, std::vector<Reminder>& reminders, uint32_t& version);

}  // namespace cucu
