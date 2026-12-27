#include "notice.h"

#include <Arduino.h>

namespace notice {
namespace {
constexpr uint32_t SHOW_MS = 2500;
bool active = false;
uint32_t since = 0;
cucu::Frame current;
}  // namespace

void show(const std::string& first, const std::string& second) {
  current = cucu::Frame();
  current.center(1, first);
  current.center(2, second);
  active = true;
  since = millis();
}

void hide() { active = false; }
bool visible() { return active && millis() - since < SHOW_MS; }
const cucu::Frame& frame() { return current; }

}  // namespace notice
