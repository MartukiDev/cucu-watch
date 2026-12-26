#include "messages.h"

#include <Arduino.h>
#include <Preferences.h>

namespace messages {
namespace {

constexpr uint32_t CAPACITY = 10;        // por mostrar
constexpr uint32_t SLOTS = CAPACITY + 1;  // uno más para el último mostrado

// Se escribe en una sola operación: un corte de luz deja el estado anterior o el nuevo.
struct Index {
  uint32_t head = 0;  // próximo por mostrar
  uint32_t tail = 0;  // próximo espacio libre
  char lastId[40] = "";
  uint32_t quiet = 0;  // un bit por espacio: llegó de noche
};
constexpr size_t OLD_INDEX_SIZE = sizeof(Index) - sizeof(uint32_t);  // antes de agregar quiet

Preferences prefs;
Index state;
SemaphoreHandle_t mutex;

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

String slot(uint32_t position) { return "m" + String(position % SLOTS); }
bool save(const Index& next) { return prefs.putBytes("indice", &next, sizeof(next)) == sizeof(next); }
std::string read(uint32_t position) { return prefs.getString(slot(position).c_str(), "").c_str(); }

}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("mensajes", false);
  Index stored;
  const size_t size = prefs.isKey("indice") ? prefs.getBytes("indice", &stored, sizeof(stored)) : 0;
  if ((size == sizeof(stored) || size == OLD_INDEX_SIZE) && stored.tail - stored.head <= CAPACITY)
    state = stored;
}

Received receive(const char* id, const std::string& encoded, bool quiet) {
  Lock lock;
  if (strcmp(id, state.lastId) == 0) return Received::Duplicate;
  if (state.tail - state.head >= CAPACITY) return Received::Full;
  if (prefs.putString(slot(state.tail).c_str(), encoded.c_str()) != encoded.size()) return Received::Failed;
  Index next = state;
  const uint32_t bit = 1u << (state.tail % SLOTS);
  next.quiet = quiet ? next.quiet | bit : next.quiet & ~bit;
  ++next.tail;
  strlcpy(next.lastId, id, sizeof(next.lastId));
  if (!save(next)) return Received::Failed;
  state = next;
  return Received::Stored;
}

bool isFull() {
  Lock lock;
  return state.tail - state.head >= CAPACITY;
}

bool takeNext(std::string& encoded, bool& quiet) {
  Lock lock;
  if (state.head == state.tail) return false;
  encoded = read(state.head);
  quiet = state.quiet & (1u << (state.head % SLOTS));
  ++state.head;
  save(state);
  return true;
}

std::string last() {
  Lock lock;
  return state.head == 0 ? "" : read(state.head - 1);
}

}  // namespace messages
