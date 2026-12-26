#include "lcd_text.h"

#include <cstring>

namespace cucu {

const uint8_t LCD_GLYPHS[8][8] = {
    {0x02, 0x04, 0x0E, 0x01, 0x0F, 0x11, 0x0F, 0x00},  // á
    {0x02, 0x04, 0x0E, 0x11, 0x1F, 0x10, 0x0E, 0x00},  // é
    {0x02, 0x04, 0x00, 0x0C, 0x04, 0x04, 0x0E, 0x00},  // í
    {0x02, 0x04, 0x0E, 0x11, 0x11, 0x11, 0x0E, 0x00},  // ó
    {0x02, 0x04, 0x11, 0x11, 0x11, 0x13, 0x0D, 0x00},  // ú
    {0x04, 0x00, 0x04, 0x08, 0x10, 0x11, 0x0E, 0x00},  // ¿
    {0x04, 0x00, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00},  // ¡
    {0x00, 0x0A, 0x1F, 0x1F, 0x0E, 0x04, 0x00, 0x00},  // corazón
};

namespace {

// Decodifica un punto de código y avanza i. Devuelve 0 si la secuencia es inválida.
uint32_t nextCodepoint(const std::string& s, size_t& i) {
  const uint8_t lead = s[i++];
  if (lead < 0x80) return lead;
  int extra;
  uint32_t cp;
  if ((lead & 0xE0) == 0xC0) { extra = 1; cp = lead & 0x1F; }
  else if ((lead & 0xF0) == 0xE0) { extra = 2; cp = lead & 0x0F; }
  else if ((lead & 0xF8) == 0xF0) { extra = 3; cp = lead & 0x07; }
  else return 0;
  while (extra-- > 0) {
    if (i >= s.size() || (static_cast<uint8_t>(s[i]) & 0xC0) != 0x80) return 0;
    cp = (cp << 6) | (s[i++] & 0x3F);
  }
  return cp;
}

bool isHeart(uint32_t cp) {
  return cp == 0x2665 || cp == 0x2764 || cp == 0x2763 || (cp >= 0x1F493 && cp <= 0x1F49F) ||
         cp == 0x1F5A4 || cp == 0x1F90D || cp == 0x1F90E || cp == 0x1F9E1 ||
         (cp >= 0x1FA75 && cp <= 0x1FA77);
}

void append(std::string& out, uint32_t cp) {
  if (cp == '\n') { out += '\n'; return; }
  if (cp == '\t') { out += ' '; return; }
  if (cp == '\\') { out += '/'; return; }  // en la ROM A00 es un yen
  if (cp == '~') { out += '-'; return; }   // en la ROM A00 es una flecha
  if (cp >= 0x20 && cp < 0x7F) { out += static_cast<char>(cp); return; }
  if (isHeart(cp)) { out += static_cast<char>(LCD_HEART); return; }
  switch (cp) {
    case 0xE1: out += static_cast<char>(LCD_A_ACUTE); return;
    case 0xE9: out += static_cast<char>(LCD_E_ACUTE); return;
    case 0xED: out += static_cast<char>(LCD_I_ACUTE); return;
    case 0xF3: out += static_cast<char>(LCD_O_ACUTE); return;
    case 0xFA: out += static_cast<char>(LCD_U_ACUTE); return;
    case 0xBF: out += static_cast<char>(LCD_INV_QUESTION); return;
    case 0xA1: out += static_cast<char>(LCD_INV_EXCLAMATION); return;
    case 0xF1: case 0xD1: out += '\xEE'; return;  // ñ y Ñ
    case 0xFC: out += '\xF5'; return;             // ü
    case 0xB0: case 0xBA: out += '\xDF'; return;  // °
    case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: out += 'A'; return;
    case 0xC8: case 0xC9: case 0xCA: case 0xCB: out += 'E'; return;
    case 0xCC: case 0xCD: case 0xCE: case 0xCF: out += 'I'; return;
    case 0xD2: case 0xD3: case 0xD4: case 0xD5: case 0xD6: out += 'O'; return;
    case 0xD9: case 0xDA: case 0xDB: case 0xDC: out += 'U'; return;
    case 0xE0: case 0xE2: case 0xE3: case 0xE4: out += 'a'; return;
    case 0xE8: case 0xEA: case 0xEB: out += 'e'; return;
    case 0xEC: case 0xEE: case 0xEF: out += 'i'; return;
    case 0xF2: case 0xF4: case 0xF5: case 0xF6: out += 'o'; return;
    case 0xF9: case 0xFB: out += 'u'; return;
    case 0xC7: out += 'C'; return;
    case 0xE7: out += 'c'; return;
    case 0xA0: out += ' '; return;
    case 0x2018: case 0x2019: case 0xB4: out += '\''; return;
    case 0x201C: case 0x201D: case 0xAB: case 0xBB: out += '"'; return;
    case 0x2013: case 0x2014: out += '-'; return;
    case 0x2026: out += "..."; return;
    case 0x20AC: out += "EUR"; return;
    // Caritas comunes. Mantener igual que FACES en lib/lcd.ts.
    case 0x1F642: case 0x1F60A: case 0x263A: out += ":)"; return;
    case 0x1F600: case 0x1F601: case 0x1F602: case 0x1F603: case 0x1F604: case 0x1F923: out += ":D"; return;
    case 0x1F609: out += ";)"; return;
    case 0x1F617: case 0x1F618: case 0x1F619: case 0x1F61A: out += ":*"; return;
    case 0x1F622: case 0x1F62D: case 0x1F641: case 0x2639: out += ":("; return;
    default: return;
  }
}

int columns(const std::string& text) { return static_cast<int>(text.size()); }

}  // namespace

std::string toLcd(const std::string& utf8) {
  std::string out;
  out.reserve(utf8.size());
  for (size_t i = 0; i < utf8.size();) append(out, nextCodepoint(utf8, i));
  return out;
}

Frame::Frame() { std::memset(cells, ' ', sizeof(cells)); }

void Frame::put(int row, int col, const std::string& utf8) { putEncoded(row, col, toLcd(utf8)); }

void Frame::putEncoded(int row, int col, const std::string& text) {
  if (row < 0 || row >= LCD_ROWS) return;
  for (char c : text) {
    if (col >= LCD_COLS) return;
    if (col >= 0) cells[row][col] = c == '\n' ? ' ' : c;
    ++col;
  }
}

void Frame::center(int row, const std::string& utf8) {
  const int width = columns(toLcd(utf8));
  put(row, width >= LCD_COLS ? 0 : (LCD_COLS - width) / 2, utf8);
}

void Frame::right(int row, const std::string& utf8) {
  put(row, LCD_COLS - columns(toLcd(utf8)), utf8);
}

}  // namespace cucu
