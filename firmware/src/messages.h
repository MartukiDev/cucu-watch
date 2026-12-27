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
  bool canReply = false;  // false también en los que llegaron con un firmware sin menú
  std::string reply;  // UTF-8; vacía si no se ha respondido
};
int shownCount();
Shown shown(int back);
void markRead(int back);
void reply(int back, const std::string& text);  // UTF-8. También lo marca como leído; solo vale la primera

// Leídos o respondidos que el servidor todavía no sabe. reply queda vacío si no hay respuesta.
bool nextReadToReport(std::string& id, std::string& reply);
void readReported(const std::string& id, const std::string& reply);

}  // namespace messages
