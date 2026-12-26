#include "display.h"

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>

#include "pins.h"

namespace display {
namespace {

constexpr uint8_t ADDRESSES[] = {0x27, 0x3F};
constexpr uint32_t CHECK_MS = 3000;

LiquidCrystal_I2C devices[] = {{ADDRESSES[0], cucu::LCD_COLS, cucu::LCD_ROWS},
                               {ADDRESSES[1], cucu::LCD_COLS, cucu::LCD_ROWS}};
LiquidCrystal_I2C* lcd = nullptr;  // nullptr: no responde
uint8_t address = 0;
cucu::Frame shown;
bool light = true;
uint32_t lastCheck = 0;

bool responds(uint8_t target) {
  Wire.beginTransmission(target);
  return Wire.endTransmission() == 0;
}

// Un reinicio en plena escritura puede dejar al LCD reteniendo SDA. Se suelta
// con pulsos de reloj y una condición de parada.
void recoverBus() {
  Wire.end();
  pinMode(PIN_SDA, INPUT_PULLUP);
  pinMode(PIN_SCL, INPUT_PULLUP);
  delayMicroseconds(50);
  const int sda = digitalRead(PIN_SDA), scl = digitalRead(PIN_SCL);
  if (!sda || !scl) Serial.printf("I2C trabado: SDA=%d SCL=%d\n", sda, scl);
  digitalWrite(PIN_SCL, HIGH);
  pinMode(PIN_SCL, OUTPUT_OPEN_DRAIN | PULLUP);
  for (int i = 0; i < 9; ++i) {
    digitalWrite(PIN_SCL, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SCL, HIGH);
    delayMicroseconds(10);
  }
  digitalWrite(PIN_SDA, LOW);
  pinMode(PIN_SDA, OUTPUT_OPEN_DRAIN | PULLUP);
  delayMicroseconds(10);
  digitalWrite(PIN_SDA, HIGH);
  delayMicroseconds(10);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setTimeOut(50);
}

void detect() {
  recoverBus();
  for (size_t i = 0; i < 2; ++i) {
    if (!responds(ADDRESSES[i])) continue;
    address = ADDRESSES[i];
    lcd = &devices[i];
    Serial.printf("LCD en 0x%02X\n", address);
    lcd->init();
    for (uint8_t g = 0; g < 8; ++g) {
      uint8_t glyph[8];
      memcpy(glyph, cucu::LCD_GLYPHS[g], sizeof(glyph));
      lcd->createChar(g, glyph);
    }
    lcd->clear();
    if (light) lcd->backlight(); else lcd->noBacklight();
    shown = cucu::Frame();
    return;
  }
  Serial.println("El LCD no responde en 0x27 ni 0x3F");
}

// Si el LCD se desconecta y vuelve, hay que inicializarlo de nuevo.
void check() {
  if (millis() - lastCheck < CHECK_MS) return;
  if (lcd && !responds(address)) lcd = nullptr;
  if (!lcd) detect();
  lastCheck = millis();
}

}  // namespace

void begin() {
  detect();
  lastCheck = millis();
}

void show(const cucu::Frame& frame) {
  check();
  if (!lcd) return;
  for (int row = 0; row < cucu::LCD_ROWS; ++row) {
    int cursor = -1;  // columna donde quedó el cursor en esta fila
    for (int col = 0; col < cucu::LCD_COLS; ++col) {
      const char c = frame.cells[row][col];
      if (c == shown.cells[row][col]) continue;
      if (cursor != col) lcd->setCursor(col, row);
      lcd->write(static_cast<uint8_t>(c));
      shown.cells[row][col] = c;
      cursor = col + 1;
    }
  }
}

void backlight(bool on) {
  if (on == light) return;
  light = on;
  if (!lcd) return;
  if (on) lcd->backlight(); else lcd->noBacklight();
}

}  // namespace display
