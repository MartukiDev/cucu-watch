#pragma once
#include <string>

#include "lcd_text.h"
#include "net.h"

// Menú del encoder: Reloj (alarmas), Mensajes (con respuestas), Pomodoro y Configuración. Solo se usa desde loop().
namespace menu {

void open();
void close();
bool offerReply();  // para el último mensaje, recién leído. false: no hay qué responder
bool isOpen();
void turn(int clicks, bool fast);
void press();
void back();  // un nivel hacia atrás; desde el principal, cierra
cucu::Frame screen(const net::Status& status);

// El pomodoro corre aunque el menú esté cerrado. Llamar en cada vuelta de loop().
void updatePomodoro(bool alarmActive);
std::string pomodoroSummary();  // vacío si no hay uno en curso
bool watchingPomodoro();        // su pantalla no se cierra sola ni retiene los mensajes

// Prende o apaga la pantalla. También se llega con 3 clics fuera del menú.
void toggleDisplay();

}  // namespace menu
