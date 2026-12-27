#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lcd_text.h"

// División de mensajes en páginas. Mismas reglas que lib/lcd.ts.
namespace cucu {

constexpr int TEXT_ROWS = 3;
constexpr uint32_t PAGE_MS = 4000;

using Pages = std::vector<std::vector<std::string>>;

Pages paginate(const std::string& encoded);  // recibe la salida de toLcd
Frame messageScreen(const Pages& pages, uint32_t elapsedMs, bool unread = false, bool replied = false);
// Recordatorio con texto, o la hora en grande si es una alarma sin texto.
Frame alarmScreen(const Pages& pages, int hour, int minute, uint32_t elapsedMs);
uint32_t messageRotationMs(const Pages& pages);  // 0 si no hay mensaje

}  // namespace cucu
