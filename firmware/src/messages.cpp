#include "messages.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>
#include <cstddef>

namespace messages {
namespace {

constexpr uint32_t CAPACITY = 10;        // por mostrar
constexpr uint32_t SLOTS = CAPACITY + 1;  // uno más para el último mostrado
constexpr size_t ID_SIZE = 37;

// Se escribe en una sola operación: un corte de luz deja el estado anterior o el nuevo.
struct Index {
  uint32_t head = 0;  // próximo por mostrar
  uint32_t tail = 0;  // próximo espacio libre
  char lastId[40] = "";
  uint32_t quiet = 0;  // un bit por espacio: llegó de noche
  uint32_t unread = 0;    // un bit por espacio
  uint32_t toReport = 0;  // un bit por espacio: leído, falta avisar al servidor
  char ids[SLOTS][ID_SIZE] = {};
};
// Versiones anteriores, que terminaban antes. Lo que falta queda en cero: sus mensajes cuentan como leídos.
constexpr size_t SIZE_BEFORE_QUIET = offsetof(Index, quiet);
constexpr size_t SIZE_BEFORE_READ = offsetof(Index, unread);

Preferences prefs;
Index state;
SemaphoreHandle_t mutex;

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

String slot(uint32_t position) { return "m" + String(position % SLOTS); }
bool save(const Index& next) { return prefs.putBytes("indice", &next, sizeof(next)) == sizeof(next); }
uint32_t bitOf(uint32_t position) { return 1u << (position % SLOTS); }
int countShown() { return std::min(state.head, SLOTS - (state.tail - state.head)); }
std::string read(uint32_t position) { return prefs.getString(slot(position).c_str(), "").c_str(); }

}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  prefs.begin("mensajes", false);
  Index stored;
  const size_t size = prefs.isKey("indice") ? prefs.getBytes("indice", &stored, sizeof(stored)) : 0;
  if ((size == sizeof(stored) || size == SIZE_BEFORE_QUIET || size == SIZE_BEFORE_READ) && stored.tail - stored.head <= CAPACITY)
    state = stored;
}

Received receive(const char* id, const std::string& encoded, bool quiet) {
  Lock lock;
  if (strcmp(id, state.lastId) == 0) return Received::Duplicate;
  if (state.tail - state.head >= CAPACITY) return Received::Full;
  if (prefs.putString(slot(state.tail).c_str(), encoded.c_str()) != encoded.size()) return Received::Failed;
  Index next = state;
  const uint32_t bit = bitOf(state.tail);
  next.quiet = quiet ? next.quiet | bit : next.quiet & ~bit;
  next.unread |= bit;
  next.toReport &= ~bit;
  strlcpy(next.ids[state.tail % SLOTS], id, ID_SIZE);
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
  quiet = state.quiet & bitOf(state.head);
  ++state.head;
  save(state);
  return true;
}

int shownCount() {
  Lock lock;
  return countShown();
}

Shown shown(int back) {
  Lock lock;
  if (back < 0 || back >= countShown()) return {};
  const uint32_t position = state.head - 1 - back;
  return {read(position), (state.unread & bitOf(position)) != 0};
}

void markRead(int back) {
  Lock lock;
  if (back < 0 || back >= countShown()) return;
  const uint32_t bit = bitOf(state.head - 1 - back);
  if (!(state.unread & bit)) return;
  state.unread &= ~bit;
  state.toReport |= bit;
  save(state);
}

bool nextReadToReport(std::string& id) {
  Lock lock;
  for (uint32_t i = 0; i < SLOTS; ++i) {
    if (!(state.toReport & (1u << i))) continue;
    id = state.ids[i];
    return true;
  }
  return false;
}

void readReported(const std::string& id) {
  Lock lock;
  for (uint32_t i = 0; i < SLOTS; ++i)
    if (id == state.ids[i]) state.toReport &= ~(1u << i);
  save(state);
}

}  // namespace messages
