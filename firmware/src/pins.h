#pragma once
#include <cstdint>

// Mismos pines que LoveBox.
constexpr uint8_t PIN_SDA = 21;
constexpr uint8_t PIN_SCL = 22;
constexpr uint8_t PIN_BUZZER = 25;
constexpr uint8_t PIN_BOOT_BUTTON = 0;  // viene en la placa

// Reservados para el encoder rotatorio. Tienen pull-up interno y no
// intervienen en el arranque (a diferencia de 0, 2, 5, 12 y 15).
constexpr uint8_t PIN_ENCODER_A = 32;
constexpr uint8_t PIN_ENCODER_B = 33;
constexpr uint8_t PIN_ENCODER_BUTTON = 27;
