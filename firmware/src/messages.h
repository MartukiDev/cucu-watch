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
std::string last();                   // vacío si no hay

}  // namespace messages
