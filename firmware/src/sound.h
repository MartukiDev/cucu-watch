#pragma once
// Buzzer en su propia tarea: las melodías no bloquean la pantalla.
namespace sound {
enum class Melody { None, Message, Alarm, Pomodoro, Celebration };
void begin();
void play(Melody melody);  // reemplaza a la que esté sonando; Alarm se repite hasta None
}  // namespace sound
