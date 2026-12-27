#include "melodies.h"

#include <Arduino.h>
#include <LittleFS.h>

namespace melodies {
namespace {
constexpr const char* PATH = "/melodias";
constexpr const char* NEXT_PATH = "/melodias.new";
SemaphoreHandle_t mutex;
std::vector<cucu::Melody> current;
bool mounted = false;

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

const cucu::Melody* find(uint32_t key) {
  for (const cucu::Melody& m : current)
    if (key && cucu::melodyKey(m.id) == key) return &m;
  return nullptr;
}
}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  // La partición de min_spiffs.csv se llama "spiffs". La primera vez se formatea.
  mounted = LittleFS.begin(true, "/littlefs", 2, "spiffs");
  if (!mounted) return Serial.println("Melodias: sin almacenamiento, se piden en cada arranque"), void();
  if (!LittleFS.exists(PATH)) return;
  File file = LittleFS.open(PATH, "r");
  current = cucu::parseMelodies(file.readString().c_str());
}

void set(std::vector<cucu::Melody> next) {
  const std::string text = cucu::serialize(next);
  {
    Lock lock;
    if (text == cucu::serialize(current)) return;  // llega con cada sincronización
    current = std::move(next);
  }
  if (!mounted) return;
  // Se escribe aparte y se renombra: un corte de luz deja la lista anterior o la nueva.
  File file = LittleFS.open(NEXT_PATH, "w");
  const bool saved = file && file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size()) == text.size();
  file.close();
  if (!saved || !LittleFS.rename(NEXT_PATH, PATH)) Serial.println("Melodias: no se pudieron guardar");
}

std::vector<Entry> list() {
  Lock lock;
  std::vector<Entry> entries = {{0, "Original"}};
  for (const cucu::Melody& m : current) entries.push_back({cucu::melodyKey(m.id), m.name});
  return entries;
}

std::string nameOf(uint32_t key) {
  Lock lock;
  const cucu::Melody* melody = find(key);
  return melody ? melody->name : "Original";
}

std::string idOf(uint32_t key) {
  Lock lock;
  const cucu::Melody* melody = find(key);
  return melody ? melody->id : "";
}

std::vector<cucu::Note> notesOf(uint32_t key) {
  Lock lock;
  const cucu::Melody* melody = find(key);
  return melody ? melody->notes : std::vector<cucu::Note>();
}

}  // namespace melodies
