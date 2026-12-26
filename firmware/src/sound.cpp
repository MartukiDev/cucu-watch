#include "sound.h"

#include <Arduino.h>

#include "pins.h"

namespace sound {
namespace {

constexpr uint8_t CHANNEL = 0;

struct Note {
  uint16_t hz;  // 0: silencio
  uint16_t ms;
};

// "Cu-cú, cu-cú" y un remate ascendente.
constexpr Note MESSAGE[] = {{784, 180}, {0, 40}, {659, 320}, {0, 160}, {784, 180}, {0, 40},
                            {659, 320}, {0, 160}, {784, 110}, {988, 110}, {1319, 300}};

QueueHandle_t requests;

// Espera la duración de la nota; true si llegó otra orden.
bool interrupted(uint32_t ms) {
  Melody ignored;
  return xQueuePeek(requests, &ignored, pdMS_TO_TICKS(ms)) == pdTRUE;
}

void run(void*) {
  for (;;) {
    Melody melody;
    xQueueReceive(requests, &melody, portMAX_DELAY);
    if (melody == Melody::Message) {
      for (const Note& note : MESSAGE) {
        ledcWriteTone(CHANNEL, note.hz);
        if (interrupted(note.ms)) break;
      }
    }
    ledcWriteTone(CHANNEL, 0);
  }
}

}  // namespace

void begin() {
  ledcSetup(CHANNEL, 1000, 10);
  ledcAttachPin(PIN_BUZZER, CHANNEL);
  ledcWrite(CHANNEL, 0);
  requests = xQueueCreate(1, sizeof(Melody));
  xTaskCreatePinnedToCore(run, "sonido", 3072, nullptr, 2, nullptr, 1);
}

void play(Melody melody) { xQueueOverwrite(requests, &melody); }

}  // namespace sound
