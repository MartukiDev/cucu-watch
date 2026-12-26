#pragma once
#include <string>
#include <vector>

#include "alarms.h"

// Recordatorios en memoria no volátil y alarma en curso. Seguro entre tareas.
namespace alarm_clock {

struct Snapshot {
  cucu::Alarms::State state = cucu::Alarms::State::Idle;
  uint32_t serial = 0;     // cambia con cada alarma que suena
  std::string reminderId;
  std::string occurrence;  // "2026-12-26T09:00", hora local programada
  std::string text;        // códigos del LCD
  int hour = 0;
  int minute = 0;
  uint32_t elapsedMs = 0;
  bool ringing() const { return state == cucu::Alarms::State::Ringing; }
  bool active() const { return state != cucu::Alarms::State::Idle; }
};

void begin(bool resync);  // resync: pedir todo de nuevo al servidor
void update();  // llamar seguido desde loop(), con la hora ya sincronizada
Snapshot snapshot();
void silence();
int secondsToNext(int limit);

uint32_t version();
void sync(std::vector<cucu::Reminder> reminders, uint32_t version);

}  // namespace alarm_clock
