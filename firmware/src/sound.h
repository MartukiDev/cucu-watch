#pragma once
#include <vector>

#include "melody.h"

// Buzzer en su propia tarea: las melodías no bloquean la pantalla.
namespace sound {
enum class Melody { None, Message, Alarm, AlarmOnce, Pomodoro, Celebration, Custom };
void begin();
void play(Melody melody);  // reemplaza a la que esté sonando; Alarm se repite hasta None
// Notas de la web; si vienen vacías toca `original`. repeat: hasta None, como una alarma.
void play(std::vector<cucu::Note> notes, bool repeat, Melody original);
}  // namespace sound
