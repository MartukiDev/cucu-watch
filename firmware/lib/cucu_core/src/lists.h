#pragma once
#include <ctime>
#include <string>
#include <vector>

#include "lcd_text.h"
#include "reminders.h"

// Listas del menú: título arriba y tres filas que se desplazan.
namespace cucu {

struct Row {
  std::string label;  // UTF-8
  std::string value;  // a la derecha
  std::string text = "";  // sigue al label, ya en códigos del LCD
};

Frame listScreen(const std::string& title, const std::vector<Row>& rows, int selected);

// true si va a sonar. Una de una sola vez que ya pasó cuenta como apagada.
bool isOn(const Reminder& reminder, time_t nowUtc);
// La prende o la apaga. Si era de una vez y ya pasó, la mueve a su próximo horario.
Reminder toggled(Reminder reminder, time_t nowUtc);
Row alarmRow(const Reminder& reminder, time_t nowUtc);  // "07:00 LMXJV--" o "07:00 Tomar agua", y "Sí" o "No"

}  // namespace cucu
