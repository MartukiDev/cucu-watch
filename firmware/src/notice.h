#pragma once
#include <string>

#include "lcd_text.h"

// Aviso breve que tapa la pantalla ("Leído ♥"). Solo se usa desde loop().
namespace notice {
void show(const std::string& first, const std::string& second = "");
void hide();
bool visible();
const cucu::Frame& frame();
}  // namespace notice
