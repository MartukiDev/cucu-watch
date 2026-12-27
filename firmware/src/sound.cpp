#include "sound.h"

#include <Arduino.h>

#include "pins.h"

namespace sound {
namespace {

constexpr uint8_t CHANNEL = 0;

using cucu::Note;

// "Cu-cú, cu-cú" y un remate ascendente.
constexpr Note MESSAGE[] = {{784, 180}, {0, 40}, {659, 320}, {0, 160}, {784, 180}, {0, 40},
                            {659, 320}, {0, 160}, {784, 110}, {988, 110}, {1319, 300}};

// Arpegio que sube y se repite: más insistente que el de los mensajes.
constexpr Note ALARM[] = {{1047, 120}, {0, 30}, {1319, 120}, {0, 30}, {1568, 120}, {0, 30},
                          {2093, 240}, {0, 120}, {1568, 120}, {0, 30}, {2093, 320}, {0, 500}};

// Dos toques cortos y uno largo, dos veces: cambio de etapa.
constexpr Note POMODORO[] = {{1319, 100}, {0, 60}, {1319, 100}, {0, 60}, {1760, 350}, {0, 250},
                             {1319, 100}, {0, 60}, {1319, 100}, {0, 60}, {1760, 350}};

// Fanfarria corta que sube y termina en un acorde largo, dos veces: llegó el día.
constexpr Note CELEBRATION[] = {
    {784, 130}, {0, 30}, {784, 130}, {0, 30}, {1047, 260}, {0, 40}, {1319, 260}, {0, 40}, {1568, 420}, {0, 80},
    {1319, 150}, {0, 30}, {1568, 150}, {0, 30}, {2093, 650}, {0, 350},
    {784, 130}, {0, 30}, {784, 130}, {0, 30}, {1047, 260}, {0, 40}, {1319, 260}, {0, 40}, {1568, 420}, {0, 80},
    {1760, 150}, {0, 30}, {1976, 150}, {0, 30}, {2093, 900}};

QueueHandle_t requests;
SemaphoreHandle_t mutex;  // protege custom y customRepeat
std::vector<Note> custom;
bool customRepeat = false;
constexpr uint32_t GAP_MS = 20;           // separa dos notas iguales; igual que lib/melody.ts
constexpr uint32_t REPEAT_GAP_MS = 700;

// Espera la duración de la nota; true si llegó otra orden.
bool interrupted(uint32_t ms) {
  Melody ignored;
  return xQueuePeek(requests, &ignored, pdMS_TO_TICKS(ms)) == pdTRUE;
}

// false si la interrumpió otra orden.
template <size_t N>
bool playNotes(const Note (&notes)[N]) {
  for (const Note& note : notes) {
    ledcWriteTone(CHANNEL, note.hz);
    if (interrupted(note.ms)) return false;
  }
  return true;
}

void playCustom() {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const std::vector<Note> notes = custom;
  const bool repeat = customRepeat;
  xSemaphoreGive(mutex);
  do {
    for (const Note& note : notes) {
      ledcWriteTone(CHANNEL, note.hz);
      if (interrupted(note.ms > GAP_MS ? note.ms - GAP_MS : note.ms)) return;
      ledcWriteTone(CHANNEL, 0);
      if (interrupted(GAP_MS)) return;
    }
  } while (repeat && !interrupted(REPEAT_GAP_MS));
}

void run(void*) {
  for (;;) {
    Melody melody;
    xQueueReceive(requests, &melody, portMAX_DELAY);
    if (melody == Melody::Message) playNotes(MESSAGE);
    if (melody == Melody::Pomodoro) playNotes(POMODORO);
    if (melody == Melody::Celebration) playNotes(CELEBRATION);
    if (melody == Melody::AlarmOnce) playNotes(ALARM);
    if (melody == Melody::Alarm) while (playNotes(ALARM)) {}
    if (melody == Melody::Custom) playCustom();
    ledcWriteTone(CHANNEL, 0);
  }
}

}  // namespace

void begin() {
  ledcSetup(CHANNEL, 1000, 10);
  ledcAttachPin(PIN_BUZZER, CHANNEL);
  ledcWrite(CHANNEL, 0);
  mutex = xSemaphoreCreateMutex();
  requests = xQueueCreate(1, sizeof(Melody));
  xTaskCreatePinnedToCore(run, "sonido", 3072, nullptr, 2, nullptr, 1);
}

void play(Melody melody) { xQueueOverwrite(requests, &melody); }

void play(std::vector<Note> notes, bool repeat, Melody original) {
  if (notes.empty()) return play(original);
  xSemaphoreTake(mutex, portMAX_DELAY);
  custom = std::move(notes);
  customRepeat = repeat;
  xSemaphoreGive(mutex);
  play(Melody::Custom);
}

}  // namespace sound
