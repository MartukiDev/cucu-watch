#include "alarms.h"

#include <algorithm>

namespace cucu {

namespace {
uint32_t hashOf(const std::string& id) {  // FNV-1a
  uint32_t hash = 2166136261u;
  for (char c : id) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
  return hash;
}
}  // namespace

void Alarms::setReminders(std::vector<Reminder> reminders) {
  reminders_ = std::move(reminders);
  if (state_ == State::Idle) return;
  const bool exists = std::any_of(reminders_.begin(), reminders_.end(),
                                  [&](const Reminder& r) { return r.id == current_.id; });
  if (!exists) state_ = State::Idle;
}

time_t Alarms::scheduledBetween(const Reminder& reminder, time_t from, time_t to) const {
  // El rango es corto, pero puede cruzar la medianoche o un cambio de hora.
  for (time_t probe = from - 86400; probe <= to + 86400; probe += 43200) {
    tm local;
    localtime_r(&probe, &local);
    const Date date{local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
    if (!occursOn(reminder, date)) continue;
    const time_t at = wallClockToUtc(date, reminder.hour, reminder.minute);
    if (at >= from && at <= to) return at;
  }
  return 0;
}

bool Alarms::alreadyFired(const Reminder& reminder, time_t at) const {
  const uint32_t hash = hashOf(reminder.id);
  return std::any_of(fired_.begin(), fired_.end(), [&](const Fired& f) {
    return f.reminder == hash && f.at == static_cast<uint32_t>(at);
  });
}

bool Alarms::update(time_t nowUtc, uint32_t nowMs) {
  if (state_ == State::Ringing) {
    if (nowMs - stateSince_ < RING_MS) return false;
    silence(nowMs);
  }
  if (state_ == State::Visible && nowMs - stateSince_ >= AFTER_RING_MS) state_ = State::Idle;

  const Reminder* next = nullptr;
  time_t nextAt = 0;
  for (const Reminder& r : reminders_) {
    const time_t at = scheduledBetween(r, nowUtc - LATE_LIMIT_S, nowUtc);
    if (!at || at <= static_cast<time_t>(r.since) || alreadyFired(r, at)) continue;
    if (!next || at < nextAt) {
      next = &r;
      nextAt = at;
    }
  }
  if (!next) return false;

  current_ = *next;
  scheduledAt_ = nextAt;
  state_ = State::Ringing;
  stateSince_ = shownSince_ = nowMs;
  fired_.erase(std::remove_if(fired_.begin(), fired_.end(),
                              [&](const Fired& f) { return f.at + 2 * LATE_LIMIT_S < static_cast<uint32_t>(nowUtc); }),
               fired_.end());
  fired_.push_back({hashOf(next->id), static_cast<uint32_t>(nextAt)});
  return true;
}

void Alarms::silence(uint32_t nowMs) {
  if (state_ != State::Ringing) return;
  state_ = State::Visible;
  stateSince_ = nowMs;
}

int Alarms::secondsToNext(time_t nowUtc, int limit) const {
  int best = limit;
  for (const Reminder& r : reminders_) {
    const time_t at = scheduledBetween(r, nowUtc + 1, nowUtc + limit);
    if (at) best = std::min(best, static_cast<int>(at - nowUtc));
  }
  return best;
}

}  // namespace cucu
