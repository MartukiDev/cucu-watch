#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Melodías puestas en la web. El reloj recibe las notas ya calculadas (lib/melody.ts).
namespace cucu {

constexpr size_t MAX_MELODIES = 10;  // igual que en la base de datos
constexpr size_t MAX_NOTES = 150;

struct Note {
  uint16_t hz;  // 0: silencio
  uint16_t ms;
};

struct Melody {
  std::string id;    // UUID
  std::string name;  // códigos del LCD
  std::vector<Note> notes;
};

// Con 32 bits basta para distinguir 10. Ocupa menos que el UUID en cada alarma guardada. 0: la original.
uint32_t melodyKey(const std::string& id);
std::vector<Note> parseNotes(const std::string& text);  // "880,500,0,100"; vacío si algo no calza

std::string serialize(const std::vector<Melody>& melodies);
std::vector<Melody> parseMelodies(const std::string& text);

}  // namespace cucu
