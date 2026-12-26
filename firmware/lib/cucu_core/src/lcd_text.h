#pragma once
#include <cstdint>
#include <string>

// Texto UTF-8 -> códigos del HD44780 (ROM A00 más 8 caracteres propios).
namespace cucu {

constexpr int LCD_COLS = 20;
constexpr int LCD_ROWS = 4;

// El HD44780 repite los caracteres propios 0-7 en 8-15. El 0 se escribe
// como 8 para que ningún código sea fin de cadena ni salto de línea.
enum LcdCode : char {
  LCD_A_ACUTE = 8,
  LCD_E_ACUTE = 1,
  LCD_I_ACUTE = 2,
  LCD_O_ACUTE = 3,
  LCD_U_ACUTE = 4,
  LCD_INV_QUESTION = 5,
  LCD_INV_EXCLAMATION = 6,
  LCD_HEART = 7,
};
extern const uint8_t LCD_GLYPHS[8][8];  // índice = código % 8

// Conserva '\n'. Los emojis sin equivalente desaparecen.
std::string toLcd(const std::string& utf8);

struct Frame {
  char cells[LCD_ROWS][LCD_COLS];
  Frame();
  void put(int row, int col, const std::string& utf8);
  void putEncoded(int row, int col, const std::string& text);  // ya pasado por toLcd
  void center(int row, const std::string& utf8);
  void right(int row, const std::string& utf8);
  std::string row(int r) const { return std::string(cells[r], LCD_COLS); }
};

}  // namespace cucu
