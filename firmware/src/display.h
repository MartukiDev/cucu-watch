#pragma once
#include "lcd_text.h"

// LCD 20x4 por I2C. Solo escribe las celdas que cambiaron.
namespace display {
void begin();
void show(const cucu::Frame& frame);
void backlight(bool on);
}  // namespace display
