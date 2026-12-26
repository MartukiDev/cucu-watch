#pragma once
// Buzzer en su propia tarea: las melodías no bloquean la pantalla.
namespace sound {
enum class Melody { None, Message };
void begin();
void play(Melody melody);  // reemplaza a la que esté sonando; None la detiene
}  // namespace sound
