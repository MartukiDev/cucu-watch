#pragma once
#include <string>
#include <vector>

#include "countdown.h"

// Respuestas y cuentas regresivas puestas en la web, en memoria no volátil. Seguro entre tareas.
namespace extras {
void begin();
std::vector<std::string> replies();  // UTF-8
void setReplies(const std::vector<std::string>& next);
std::vector<cucu::Countdown> countdowns(const cucu::Date& today);  // solo las vigentes
// La que debe sonar ahora. Cada una se entrega una sola vez, aunque se corte la luz.
bool takeAlert(const cucu::Date& today, int minute, cucu::Countdown& due);
void setCountdowns(const std::vector<cucu::Countdown>& next);
}  // namespace extras
