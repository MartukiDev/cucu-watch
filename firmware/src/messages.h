#pragma once
#include <string>

// Mensajes en memoria no volátil: cola por mostrar y último mostrado.
// Los textos se guardan ya convertidos a códigos del LCD.
namespace messages {

enum class Received { Stored, Duplicate, Full, Failed };

void begin();
// quiet: llegó de noche, se mostrará sin sonido.
Received receive(const char* id, const std::string& encoded, bool quiet);  // si Stored o Duplicate, se puede hacer ACK
bool isFull();
bool takeNext(std::string& encoded, bool& quiet);  // el más antiguo por mostrar; pasa a ser el último

// Ya mostrados, del más nuevo (0) al más antiguo.
struct Shown {
  std::string text;  // vacío si no existe
  bool unread = false;
};
int shownCount();
Shown shown(int back);
void markRead(int back);

// Leídos que el servidor todavía no sabe.
bool nextReadToReport(std::string& id);
void readReported(const std::string& id);

}  // namespace messages
