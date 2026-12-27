#pragma once
#include <string>
#include <vector>

#include "melody.h"

// Melodías recibidas, en la partición de archivos: no ocupan la memoria de alarmas y mensajes. Seguro entre tareas.
namespace melodies {
void begin();
void set(std::vector<cucu::Melody> next);

struct Entry {
  uint32_t key;      // 0: la original
  std::string name;  // códigos del LCD
};
std::vector<Entry> list();
std::string nameOf(uint32_t key);  // "Original" si no existe
std::string idOf(uint32_t key);    // UUID; vacío si no existe
std::vector<cucu::Note> notesOf(uint32_t key);  // vacío si no existe: hay que tocar la original
}  // namespace melodies
