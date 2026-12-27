#pragma once
#include "night.h"

// Configuración vigente, en memoria no volátil. Seguro entre tareas.
namespace settings {
bool begin();  // false si aún no hay una guardada (se usan los valores iniciales)
cucu::Settings get();
void set(const cucu::Settings& next);

// Cambios hechos en el menú del reloj. Hasta que se suben, lo que llega del servidor no los pisa.
enum Field : uint8_t { NIGHT_START = 1, NIGHT_END = 2, NIGHT_DISPLAY_OFF = 4, DISPLAY_ON = 8, MESSAGE_MELODY = 16 };
struct Change {
  cucu::Settings values;
  uint8_t fields = 0;   // 0: nada pendiente
  uint32_t serial = 0;  // para no dar por subido un cambio posterior
};
void change(const cucu::Settings& next, uint8_t fields);
Change pendingUpload();
void uploaded(uint32_t serial);

// Silencio de los mensajes, elegido con el encoder. Las alarmas suenan igual.
bool silent();
void setSilent(bool on);

// Minutos del pomodoro. Solo viven en el reloj.
struct PomodoroMinutes {
  uint8_t work = 25;
  uint8_t rest = 5;
};
PomodoroMinutes pomodoro();
void setPomodoro(PomodoroMinutes next);
}  // namespace settings
