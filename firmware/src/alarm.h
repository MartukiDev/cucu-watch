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
void silence();  // deja de sonar; el texto sigue un minuto
time_t snooze();  // 0: no había nada sonando
void cancelSnooze(const std::string& id);
time_t snoozedUntil(const std::string& id);  // 0: no está pospuesta
void dismiss();  // quita también el texto
int secondsToNext(int limit);

uint32_t version();
void sync(std::vector<cucu::Reminder> reminders, uint32_t version);

// Alarmas puestas en el reloj: suenan desde ya, aunque no haya internet, y se suben cuando se pueda.
constexpr size_t MAX_REMINDERS = 50;  // igual que en la base de datos
bool add(const cucu::Reminder& reminder);  // false: no cabe
std::vector<cucu::Reminder> pendingUpload();
void uploaded(const std::string& id);

std::vector<cucu::Reminder> list();  // también las pausadas
// Prendidas o apagadas en el reloj: paused, y la fecha si era de una sola vez.
bool change(const cucu::Reminder& reminder);  // false: ya no existe
bool remove(const cucu::Reminder& reminder);
std::vector<cucu::Reminder> changesToUpload();
std::vector<cucu::Reminder> removalsToUpload();
void removalUploaded(const std::string& id);
void changeUploaded(const cucu::Reminder& sent);

}  // namespace alarm_clock
