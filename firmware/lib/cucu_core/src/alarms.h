#pragma once
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

#include "reminders.h"

namespace cucu {

constexpr uint32_t RING_MS = 30000;
constexpr uint32_t AFTER_RING_MS = 60000;  // el texto sigue visible
constexpr int SNOOZE_S = 300;
constexpr int LATE_LIMIT_S = 300;          // atraso máximo tras un corte de luz

// Decide qué alarma suena y hasta cuándo. No depende de la red.
class Alarms {
 public:
  struct Fired {
    uint32_t reminder;  // hash del id
    uint32_t at;        // instante programado (UTC)
  };
  enum class State : uint8_t { Idle, Ringing, Visible };

  void setReminders(std::vector<Reminder> reminders);  // si borraron la que suena, la apaga
  const std::vector<Reminder>& reminders() const { return reminders_; }

  // Devuelve true cuando empieza a sonar una alarma (hay que guardar fired()).
  bool update(time_t nowUtc, uint32_t nowMs);
  void silence(uint32_t nowMs);
  void dismiss() { state_ = State::Idle; }  // además quita el texto

  // Vuelve a sonar en unos 5 minutos, a la hora en punto que devuelve (0: no había nada sonando).
  time_t snooze(time_t nowUtc);
  void cancelSnooze(const std::string& id);
  time_t snoozedUntil(const std::string& id) const;  // 0: no está pospuesta
  // Pospuestas, con la hora en que suenan guardada en `since`.
  const std::vector<Reminder>& snoozed() const { return snoozed_; }
  void restoreSnoozed(std::vector<Reminder> snoozed);

  State state() const { return state_; }
  const Reminder& current() const { return current_; }
  time_t scheduledAt() const { return scheduledAt_; }
  uint32_t elapsed(uint32_t nowMs) const { return nowMs - shownSince_; }

  // Segundos hasta la próxima alarma, o `limit` si falta más.
  int secondsToNext(time_t nowUtc, int limit) const;

  // Alarmas que ya sonaron, para no repetirlas si se corta la luz.
  const std::vector<Fired>& fired() const { return fired_; }
  void restoreFired(std::vector<Fired> fired) { fired_ = std::move(fired); }

 private:
  // Horario del recordatorio más cercano dentro de [from, to]; 0 si no hay.
  time_t scheduledBetween(const Reminder& reminder, time_t from, time_t to) const;
  void dropOrphanSnoozes();
  void ring(const Reminder& reminder, time_t at, uint32_t nowMs);
  bool alreadyFired(const Reminder& reminder, time_t at) const;

  std::vector<Reminder> reminders_;
  std::vector<Fired> fired_;
  std::vector<Reminder> snoozed_;
  State state_ = State::Idle;
  Reminder current_;
  time_t scheduledAt_ = 0;
  uint32_t shownSince_ = 0;
  uint32_t stateSince_ = 0;
};

}  // namespace cucu
