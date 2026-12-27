#pragma once
#include <string>
#include <vector>

#include "lcd_text.h"
#include "reminders.h"

// Cuentas regresivas. Mismas reglas que lib/countdown.ts.
namespace cucu {

constexpr size_t MAX_COUNTDOWNS = 3;  // igual que en la base de datos

struct Countdown {
  std::string name;  // códigos del LCD
  Date date;
  int alertMinute = -1;  // minuto del día en que suena, ese día; -1: no suena
};

int daysBetween(const Date& from, const Date& to);
// Las que no han pasado, hasta MAX_COUNTDOWNS. Conserva el orden.
std::vector<Countdown> upcoming(const std::vector<Countdown>& all, const Date& today);
// true durante los primeros 5 minutos desde su hora, igual que una alarma tras un corte de luz.
bool shouldAlert(const Countdown& countdown, const Date& today, int minute);
Frame countdownScreen(const Countdown& countdown, const Date& today);

// Formato para la memoria no volátil: "2026-12-31 540 Año nuevo\n..."
std::string serialize(const std::vector<Countdown>& countdowns);
std::vector<Countdown> parseCountdowns(const std::string& text);

}  // namespace cucu
