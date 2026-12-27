#include "menu.h"

#include <Arduino.h>

#include <algorithm>
#include <ctime>
#include <vector>

#include "alarm.h"
#include "extras.h"
#include "knob.h"
#include "lists.h"
#include "melodies.h"
#include "messages.h"
#include "notice.h"
#include "pages.h"
#include "pomodoro.h"
#include "settings.h"
#include "sound.h"

namespace menu {
namespace {

enum class Page : uint8_t {
  Closed, Main, Alarms, AlarmOptions, ConfirmDelete, NewAlarm, Messages, Reply, Pomodoro, PomodoroMinutes, Config, NightTime, Info, Melodies
};
Page page = Page::Closed;
int selected = 0;

enum MainRow { ALARMS, MESSAGES, POMODORO, CONFIG, EXIT, MAIN_ROWS };
enum ConfigRow { DISPLAY_ON, NIGHT_OFF, NIGHT_START, NIGHT_END, SOUND, MELODY, INFO, CONFIG_BACK, CONFIG_ROWS };

std::vector<cucu::Reminder> alarms;  // copia de lo que se está listando
cucu::Reminder alarm;        // la elegida en AlarmOptions
cucu::TimeEditor editor;
cucu::Pomodoro pomodoro;
bool editingWork = false;  // PomodoroMinutes: trabajo o descanso
int minutes = 0;
bool editingStart = false;  // NightTime: inicio o término
cucu::Pages text;           // Messages
messages::Shown message;
uint32_t textSince = 0;
std::vector<std::string> replies;  // Reply
int replyTo = 0;                   // qué mensaje, del más nuevo (0) al más antiguo
bool replyFromMenu = false;
std::vector<melodies::Entry> tunes;  // Melodies
bool tuneForAlarm = false;           // para `alarm`, o para los mensajes

void go(Page next, int row = 0) {
  page = next;
  selected = row;
}

void loadAlarms() {
  alarms = alarm_clock::list();
  std::stable_sort(alarms.begin(), alarms.end(), [](const cucu::Reminder& a, const cucu::Reminder& b) {
    return a.hour * 60 + a.minute < b.hour * 60 + b.minute;
  });
}

int rowOf(const std::string& id) {
  for (size_t i = 0; i < alarms.size(); ++i)
    if (alarms[i].id == id) return i + 1;
  return 0;
}

std::string hourText(time_t utc) {
  tm local;
  localtime_r(&utc, &local);
  char text[8];
  strftime(text, sizeof(text), "%H:%M", &local);
  return text;
}

enum class Option : uint8_t { Toggle, Melody, CancelSnooze, Delete, Back };
std::vector<Option> alarmOptions() {
  if (alarm_clock::snoozedUntil(alarm.id))
    return {Option::Toggle, Option::Melody, Option::CancelSnooze, Option::Delete, Option::Back};
  return {Option::Toggle, Option::Melody, Option::Delete, Option::Back};
}

// En curso: lo que se elige girando.
const char* const RUNNING[] = {"Pausar", "Terminar", "Volver"};
enum PomodoroRow { START, WORK, REST, POMODORO_BACK, POMODORO_ROWS };

// selected == cantidad de mensajes es "Volver".
void loadMessage() {
  message = messages::shown(selected);
  text = cucu::paginate(message.text);
  textSince = millis();
}

void openMelodies(bool forAlarm) {
  tuneForAlarm = forAlarm;
  tunes = melodies::list();
  const uint32_t current = forAlarm ? alarm.melody : settings::get().messageMelody;
  int row = 0;
  for (size_t i = 0; i < tunes.size(); ++i)
    if (tunes[i].key == current) row = i;
  go(Page::Melodies, row);
}

// Al girar se escucha la elegida.
void previewMelody() {
  sound::play(melodies::notesOf(tunes[selected].key), false, tuneForAlarm ? sound::Melody::AlarmOnce : sound::Melody::Message);
}
void stopPreview() {
  if (!alarm_clock::snapshot().ringing()) sound::play(sound::Melody::None);  // no calla una alarma
}

void saveMelody() {
  const uint32_t key = tunes[selected].key;
  if (tuneForAlarm) {
    alarm.melody = key;
    if (!alarm_clock::change(alarm)) {
      loadAlarms();
      go(Page::Alarms);
      return notice::show("Ya no existe", "La borraron en web");
    }
  } else {
    cucu::Settings next = settings::get();
    next.messageMelody = key;
    settings::change(next, settings::MESSAGE_MELODY);
  }
  back();
}

void backToMessage() {
  go(Page::Messages, replyTo);
  loadMessage();
}

bool openReply(int back, bool fromMenu) {
  replies = extras::replies();
  if (replies.empty() || !messages::shown(back).canReply) return false;
  replyTo = back;
  replyFromMenu = fromMenu;
  go(Page::Reply);
  return true;
}

void pressReply() {
  if (selected == 0) return back();
  const std::string& text = replies[selected - 1];
  messages::reply(replyTo, text);
  notice::show("Respondiste", text);
  back();
}

int rowCount() {
  switch (page) {
    case Page::Main: return MAIN_ROWS;
    case Page::Alarms: return alarms.size() + 2;  // Nueva alarma ... Volver
    case Page::AlarmOptions: return alarmOptions().size();
    case Page::ConfirmDelete: return 2;
    case Page::Pomodoro: return pomodoro.active() ? 3 : POMODORO_ROWS;
    case Page::Messages: return messages::shownCount() + 1;
    case Page::Reply: return replies.size() + 1;  // No responder...
    case Page::Melodies: return tunes.size();
    case Page::Config: return CONFIG_ROWS;
    default: return 1;
  }
}

std::string newId() {  // UUID v4
  uint8_t b[16];
  esp_fill_random(b, sizeof(b));
  b[6] = (b[6] & 0x0F) | 0x40;
  b[8] = (b[8] & 0x3F) | 0x80;
  char id[37];
  snprintf(id, sizeof(id), "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", b[0], b[1], b[2], b[3],
           b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
  return id;
}

void saveAlarm() {
  const time_t now = time(nullptr);
  bool tomorrow = false;
  alarm = cucu::Reminder();
  alarm.id = newId();
  alarm.hour = editor.hour();
  alarm.minute = editor.minute();
  alarm.date = cucu::nextDateFor(now, alarm.hour, alarm.minute, tomorrow);
  alarm.repeat = editor.daily() ? cucu::Repeat::Daily : cucu::Repeat::Once;
  alarm.since = now;
  const bool saved = alarm_clock::add(alarm);
  loadAlarms();
  go(Page::Alarms, rowOf(alarm.id));
  if (!saved) return notice::show("No se pudo guardar", "Borra otra en la web");
  char when[24];
  snprintf(when, sizeof(when), "%s %02u:%02u", editor.daily() ? "Todos los días" : tomorrow ? "Mañana" : "Hoy", alarm.hour,
           alarm.minute);
  notice::show("Alarma guardada", when);
}

void saveNightTime() {
  cucu::Settings next = settings::get();
  (editingStart ? next.nightStart : next.nightEnd) = editor.hour() * 60 + editor.minute();
  settings::change(next, editingStart ? settings::NIGHT_START : settings::NIGHT_END);
  go(Page::Config, editingStart ? NIGHT_START : NIGHT_END);
}

void pressAlarmOption() {
  const std::vector<Option> options = alarmOptions();
  switch (options[std::min<size_t>(selected, options.size() - 1)]) {  // pudo sonar la pospuesta y quedar una menos
    case Option::Toggle: {
      const cucu::Reminder next = cucu::toggled(alarm, time(nullptr));
      if (alarm_clock::change(next)) {
        alarm = next;
        return;
      }
      loadAlarms();
      go(Page::Alarms);
      return notice::show("Ya no existe", "La borraron en web");
    }
    case Option::Melody: return openMelodies(true);
    case Option::CancelSnooze:
      alarm_clock::cancelSnooze(alarm.id);
      return go(Page::AlarmOptions);
    case Option::Delete: return go(Page::ConfirmDelete);
    case Option::Back: return back();
  }
}

void pressPomodoro() {
  if (pomodoro.active()) {
    if (selected == 0) return pomodoro.togglePause(millis());
    if (selected == 2) return back();
    pomodoro.stop();
    return go(Page::Pomodoro);
  }
  const settings::PomodoroMinutes saved = settings::pomodoro();
  switch (selected) {
    case START:
      pomodoro.start(saved.work, saved.rest, millis());
      return go(Page::Pomodoro);
    case WORK:
    case REST:
      editingWork = selected == WORK;
      minutes = editingWork ? saved.work : saved.rest;
      return go(Page::PomodoroMinutes);
    default: return back();
  }
}

void savePomodoroMinutes() {
  settings::PomodoroMinutes next = settings::pomodoro();
  (editingWork ? next.work : next.rest) = minutes;
  settings::setPomodoro(next);
  go(Page::Pomodoro, editingWork ? WORK : REST);
}

void pressConfig() {
  cucu::Settings next = settings::get();
  switch (selected) {
    case DISPLAY_ON: return toggleDisplay();
    case NIGHT_OFF:
      next.nightDisplayOff = !next.nightDisplayOff;
      return settings::change(next, settings::NIGHT_DISPLAY_OFF);
    case NIGHT_START:
    case NIGHT_END: {
      editingStart = selected == NIGHT_START;
      const int minutes = editingStart ? next.nightStart : next.nightEnd;
      editor.start(editingStart ? "Noche desde" : "Noche hasta", minutes / 60, minutes % 60, false);
      return go(Page::NightTime);
    }
    case SOUND: return settings::setSilent(!settings::silent());
    case MELODY: return openMelodies(false);
    case INFO: return go(Page::Info);
    default: return back();
  }
}

std::string clockText(int minutes) {
  char text[8];
  snprintf(text, sizeof(text), "%02u:%02u", static_cast<unsigned>(minutes / 60) % 24, static_cast<unsigned>(minutes % 60));
  return text;
}
const char* yesNo(bool value) { return value ? "Sí" : "No"; }

bool isDarkNow() {
  const time_t now = time(nullptr);
  tm local;
  localtime_r(&now, &local);
  return cucu::isDark(settings::get(), now, local.tm_hour * 60 + local.tm_min);
}

cucu::Frame infoScreen(const net::Status& status) {
  cucu::Frame frame;
  frame.put(0, 0, "Información");
  frame.put(1, 0, std::string("Ciudad: ") + settings::get().city);
  frame.put(2, 0, status.connected ? "WiFi conectado" : "Sin WiFi");
  if (status.connected) frame.put(3, 0, status.ip);
  return frame;
}

}  // namespace

void open() { go(Page::Main); }
void close() {
  if (page == Page::Melodies) stopPreview();
  go(Page::Closed);
}
bool isOpen() { return page != Page::Closed; }
bool offerReply() { return openReply(0, false); }

void turn(int clicks, bool fast) {
  if (page == Page::NewAlarm || page == Page::NightTime) return editor.turn(clicks, fast);
  if (page == Page::PomodoroMinutes) {
    minutes = std::min(std::max(minutes + clicks * (fast ? 5 : 1), 1), 90);
    return;
  }
  const int before = selected;
  selected = std::min(std::max(selected + clicks, 0), rowCount() - 1);
  if (page == Page::Melodies && selected != before) previewMelody();
  if (page == Page::Messages) loadMessage();
}

void press() {
  switch (page) {
    case Page::Closed: return;
    case Page::Main:
      if (selected == ALARMS) {
        loadAlarms();
        return go(Page::Alarms);
      }
      if (selected == POMODORO) return go(Page::Pomodoro);
      if (selected == CONFIG) return go(Page::Config);
      if (selected == EXIT) return close();
      if (messages::shownCount() == 0) return notice::show("Aún no hay mensajes");
      go(Page::Messages);
      return loadMessage();
    case Page::Alarms:
      if (selected == 0) {
        editor.start("Nueva alarma", 7, 0, true);
        return go(Page::NewAlarm);
      }
      if (selected > static_cast<int>(alarms.size())) return back();
      alarm = alarms[selected - 1];
      return go(Page::AlarmOptions);
    case Page::AlarmOptions: return pressAlarmOption();
    case Page::ConfirmDelete: {
      if (selected == 0) return back();
      const bool done = alarm_clock::remove(alarm);
      loadAlarms();
      go(Page::Alarms);
      return notice::show(done ? "Alarma borrada" : "No se pudo borrar");
    }
    case Page::Pomodoro: return pressPomodoro();
    case Page::PomodoroMinutes: return savePomodoroMinutes();
    case Page::NewAlarm:
      if (editor.next()) saveAlarm();
      return;
    case Page::NightTime:
      if (editor.next()) saveNightTime();
      return;
    case Page::Messages:
      if (selected >= messages::shownCount()) return back();
      if (message.unread) {
        messages::markRead(selected);
        if (openReply(selected, true)) return;
        message.unread = false;
        return notice::show("Leído ♥");
      }
      if (openReply(selected, true)) return;
      if (!message.reply.empty()) return notice::show("Ya respondiste", message.reply);
      return message.canReply ? notice::show("Sin respuestas", "Agrégalas en la web") : notice::show("Mensaje antiguo", "No se puede responder");
    case Page::Reply: return pressReply();
    case Page::Melodies: return saveMelody();
    case Page::Config: return pressConfig();
    case Page::Info: return back();
  }
}

void back() {
  switch (page) {
    case Page::Closed:
    case Page::Main: return close();
    case Page::Alarms: return go(Page::Main, ALARMS);
    case Page::Messages: return go(Page::Main, MESSAGES);
    case Page::Reply: return replyFromMenu ? backToMessage() : close();
    case Page::AlarmOptions:
      loadAlarms();
      return go(Page::Alarms, rowOf(alarm.id));
    case Page::ConfirmDelete: return go(Page::AlarmOptions);
    case Page::Pomodoro: return go(Page::Main, POMODORO);
    case Page::PomodoroMinutes: return go(Page::Pomodoro, editingWork ? WORK : REST);
    case Page::Config: return go(Page::Main, CONFIG);
    case Page::NewAlarm: return go(Page::Alarms);
    case Page::NightTime: return go(Page::Config, editingStart ? NIGHT_START : NIGHT_END);
    case Page::Info: return go(Page::Config, INFO);
    case Page::Melodies:
      stopPreview();
      return tuneForAlarm ? go(Page::AlarmOptions, 1) : go(Page::Config, MELODY);
  }
}

cucu::Frame screen(const net::Status& status) {
  switch (page) {
    case Page::NewAlarm:
    case Page::NightTime: return editor.screen();
    case Page::Info: return infoScreen(status);
    case Page::Messages: {
      if (selected < messages::shownCount())
        return cucu::messageScreen(text, millis() - textSince, message.unread, !message.reply.empty());
      cucu::Frame frame;
      frame.center(1, "No hay más mensajes");
      frame.center(2, "Presiona: volver");
      return frame;
    }
    case Page::Reply: {
      std::vector<cucu::Row> rows = {{"No responder", "", ""}};
      for (const std::string& reply : replies) rows.push_back({reply, "", ""});
      return cucu::listScreen("¿Responder?", rows, selected);
    }
    case Page::Melodies: {
      std::vector<cucu::Row> rows;
      for (const melodies::Entry& tune : tunes) rows.push_back({"", "", tune.name});
      return cucu::listScreen("Melodía", rows, selected);
    }
    case Page::Alarms: {
      const time_t now = time(nullptr);
      std::vector<cucu::Row> rows = {{"Nueva alarma", "", ""}};
      for (const cucu::Reminder& r : alarms) rows.push_back(cucu::alarmRow(r, now));
      rows.push_back({"Volver", "", ""});
      return cucu::listScreen("Alarmas", rows, selected);
    }
    case Page::AlarmOptions: {
      const cucu::Row row = cucu::alarmRow(alarm, time(nullptr));
      std::vector<cucu::Row> rows;
      for (Option option : alarmOptions()) {
        if (option == Option::Toggle) rows.push_back({"Prendida", row.value, ""});
        if (option == Option::Melody) rows.push_back({"Melodía: ", "", melodies::nameOf(alarm.melody)});
        if (option == Option::CancelSnooze)
          rows.push_back({"Cancelar las " + hourText(alarm_clock::snoozedUntil(alarm.id)), "", ""});
        if (option == Option::Delete) rows.push_back({"Borrar", "", ""});
        if (option == Option::Back) rows.push_back({"Volver", "", ""});
      }
      cucu::Frame frame = cucu::listScreen("", rows, selected);
      frame.putEncoded(0, 0, (cucu::toLcd(row.label) + row.text).substr(0, cucu::LCD_COLS - 4));
      return frame;
    }
    case Page::ConfirmDelete: return cucu::listScreen("¿Borrar esta alarma?", {{"No", "", ""}, {"Sí, borrar", "", ""}}, selected);
    case Page::Pomodoro: {
      if (pomodoro.active()) return pomodoro.screen(selected == 0 && pomodoro.paused() ? "Seguir" : RUNNING[selected]);
      const settings::PomodoroMinutes saved = settings::pomodoro();
      return cucu::listScreen("Pomodoro",
                              {{"Empezar", "", ""},
                               {"Trabajo", std::to_string(saved.work) + " min", ""},
                               {"Descanso", std::to_string(saved.rest) + " min", ""},
                               {"Volver", "", ""}},
                              selected);
    }
    case Page::PomodoroMinutes: {
      cucu::Frame frame;
      frame.put(0, 0, editingWork ? "Trabajo" : "Descanso");
      frame.center(1, "[" + std::to_string(minutes) + "] min");
      frame.put(3, 0, "Presiona: guardar");
      return frame;
    }
    case Page::Config: {
      const cucu::Settings s = settings::get();
      return cucu::listScreen("Configuración",
                              {{"Pantalla", yesNo(!isDarkNow()), ""},
                               {"Apagar de noche", yesNo(s.nightDisplayOff), ""},
                               {"Noche desde", clockText(s.nightStart), ""},
                               {"Noche hasta", clockText(s.nightEnd), ""},
                               {"Sonido mensajes", yesNo(!settings::silent()), ""},
                               {"Melodía: ", "", melodies::nameOf(s.messageMelody)},
                               {"Información", "", ""},
                               {"Volver", "", ""}},
                              selected);
    }
    default:
      return cucu::listScreen("Menú", {{"Reloj", "", ""}, {"Mensajes", "", ""}, {"Pomodoro", "", ""}, {"Configuración", "", ""}, {"Salir", "", ""}},
                              selected);
  }
}

void updatePomodoro(bool alarmActive) {
  const cucu::Pomodoro::Event event = pomodoro.update(millis());
  if (event == cucu::Pomodoro::Event::None) return;
  if (page == Page::Pomodoro) selected = 0;
  const settings::PomodoroMinutes saved = settings::pomodoro();
  if (event == cucu::Pomodoro::Event::StartRest) notice::show("¡A descansar!", std::to_string(saved.rest) + " minutos");
  if (event == cucu::Pomodoro::Event::StartWork) notice::show("¡A trabajar!", std::to_string(saved.work) + " minutos");
  if (event == cucu::Pomodoro::Event::Finished) notice::show("Pomodoro terminado", "¡Muy bien! ♥");
  if (!alarmActive) sound::play(sound::Melody::Pomodoro);
}

std::string pomodoroSummary() { return pomodoro.active() ? pomodoro.summary() : ""; }
bool watchingPomodoro() { return page == Page::Pomodoro && pomodoro.active(); }

void toggleDisplay() {
  cucu::Settings next = settings::get();
  next.displayOn = isDarkNow();
  if (next.displayOn) next.displayOnAt = time(nullptr);
  settings::change(next, settings::DISPLAY_ON);
  if (next.displayOn) return notice::show("Pantalla encendida");
  close();
  notice::show("Pantalla apagada", "3 clics la encienden");
}

}  // namespace menu
