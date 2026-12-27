#pragma once
#include <cstdint>
#include <ctime>

// Configuración que llega de la web, y reglas de noche y pantalla.
// Mismas reglas que lib/night.ts (shared/night-cases.json).
namespace cucu {

struct Settings {
  char city[41] = "Putaendo";
  double latitude = -32.62642;
  double longitude = -70.7184;
  int16_t nightStart = 23 * 60;  // minutos desde medianoche
  int16_t nightEnd = 8 * 60;
  bool nightDisplayOff = false;
  bool displayOn = true;     // false: apagada a mano
  uint32_t displayOnAt = 0;  // última vez que la encendieron a mano (UTC)
  // Ocupa lo que antes era relleno: el tamaño no cambió. Un valor desconocido equivale a la original.
  uint32_t messageMelody = 0;
};

static_assert(sizeof(Settings) == 80, "cambia la clave de NVS en settings.cpp");

inline bool isNight(const Settings& s, int minuteOfDay) {
  if (s.nightStart == s.nightEnd) return false;
  if (s.nightStart < s.nightEnd) return minuteOfDay >= s.nightStart && minuteOfDay < s.nightEnd;
  return minuteOfDay >= s.nightStart || minuteOfDay < s.nightEnd;
}

// true si la pantalla debe estar apagada mientras no haya una alarma o un mensaje.
inline bool isDark(const Settings& s, time_t nowUtc, int minuteOfDay) {
  if (!s.displayOn) return true;
  if (!s.nightDisplayOff || !isNight(s, minuteOfDay)) return false;
  const int minutesIntoNight = (minuteOfDay - s.nightStart + 1440) % 1440;
  return static_cast<time_t>(s.displayOnAt) < nowUtc - (minutesIntoNight + 1) * 60;
}

}  // namespace cucu
