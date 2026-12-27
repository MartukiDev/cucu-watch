// Cucú: reloj de mesa. Este núcleo solo dibuja y lee la entrada; la red va en net.cpp y cloud.cpp.
#include <Arduino.h>

#include <ctime>

#include "alarm.h"
#include "cloud.h"
#include "display.h"
#include "extras.h"
#include "input.h"
#include "knob.h"
#include "melodies.h"
#include "menu.h"
#include "messages.h"
#include "net.h"
#include "notice.h"
#include "pages.h"
#include "rotation.h"
#include "screens.h"
#include "settings.h"
#include "sound.h"

namespace {

constexpr uint32_t INFO_MS = 15000;

constexpr uint32_t MESSAGE_FIXED_MS = 60000;
constexpr uint32_t MENU_MS = 45000;   // sin tocar el encoder, el menú se cierra y cancela lo que se editaba
constexpr uint32_t AWAKE_MS = 15000;  // pantalla encendida a oscuras

cucu::Rotation rotation;
cucu::Pages lastMessage;
bool lastUnread = false;
bool lastReplied = false;
std::vector<cucu::Countdown> countdowns;  // vigentes hoy
cucu::Date today;
cucu::Countdown celebrated;  // llegó el día
bool celebrating = false;
uint32_t celebrationSince = 0;
bool messageFixed = false;  // recién llegado: no rota
uint32_t messageSince = 0;
bool infoVisible = false;
uint32_t infoSince = 0;

// Encoder
uint32_t touchedAt = 0;
bool awake = false;
cucu::ClickCounter clicks;      // solo fuera del menú
bool clickedLit = false;        // la pantalla ya estaba encendida en el primer clic
bool clickedUnread = false;     // y mostraba un mensaje sin leer

void loadLastMessage() {
  const messages::Shown last = messages::shown(0);
  lastMessage = cucu::paginate(last.text);
  lastUnread = last.unread;
  lastReplied = !last.reply.empty();
}

void backToClock() {
  messageFixed = infoVisible = false;
  loadLastMessage();  // pudo leerse en el menú
  rotation.restart(millis());
}

void finishClicks(int count, bool timeSynced) {
  if (count >= 3) {
    if (!timeSynced) return;
    menu::toggleDisplay();
    awake = false;
    return;
  }
  if (!clickedLit) return;  // a oscuras, un clic solo la enciende un momento
  if (clickedUnread) {
    messages::markRead(0);
    backToClock();
    if (!menu::offerReply()) notice::show("Leído ♥");
    return;
  }
  if (notice::visible() || infoVisible) {  // tapan lo que hay debajo: solo se cierran
    notice::hide();
    infoVisible = false;
    return;
  }
  if (!timeSynced) return;
  backToClock();
  menu::open();
}

void handleKnob(const input::State& keys, bool lit, bool timeSynced, bool weather) {
  const uint32_t now = millis();
  if (awake && now - touchedAt >= AWAKE_MS) awake = false;
  if (menu::isOpen() && !menu::watchingPomodoro() && now - touchedAt >= MENU_MS) {
    menu::close();
    backToClock();
  }
  if (keys.knob()) {
    const bool wasLit = lit || awake || notice::visible();
    touchedAt = now;
    awake = true;
    const alarm_clock::Snapshot alarm = alarm_clock::snapshot();
    if (alarm.active()) {
      if (!keys.turn) {
        alarm.ringing() ? alarm_clock::silence() : alarm_clock::dismiss();
      } else if (const time_t until = alarm_clock::snooze()) {
        tm local;
        localtime_r(&until, &local);
        char when[24];
        strftime(when, sizeof(when), "Suena a las %H:%M", &local);
        notice::show("Pospuesta 5 minutos", when);
      }
      return;
    }
    if (messageFixed) sound::play(sound::Melody::None);  // la melodía del mensaje puede ser larga
    if (celebrating) {
      celebrating = false;
      sound::play(sound::Melody::None);
      return backToClock();
    }
    if (menu::isOpen()) {
      if (keys.knobPress && notice::visible()) return notice::hide();
      notice::hide();
      if (keys.turn) menu::turn(keys.turn, keys.fastTurn);
      if (keys.knobPress) menu::press();
      if (keys.knobLongPress) menu::back();
      if (!menu::isOpen()) {
        backToClock();
        awake = false;  // si apagaron la pantalla, que se apague
      }
      return;
    }
    if (keys.knobPress) {
      if (!clicks.pending()) {
        clickedLit = wasLit;
        clickedUnread = lastUnread && !notice::visible() && !infoVisible &&
                        (messageFixed || (timeSynced && rotation.current() == cucu::Screen::Message));
      }
      clicks.press(now);
    } else if (wasLit && timeSynced && keys.knobLongPress) {
      settings::setSilent(!settings::silent());
      notice::show("Mensajes", settings::silent() ? "sin sonido" : "con sonido");
    } else if (wasLit && timeSynced && keys.turn) {
      notice::hide();
      if (messageFixed || infoVisible) return backToClock();
      rotation.step(keys.turn, now, weather, cucu::messageRotationMs(lastMessage), countdowns.size());
    }
  }
  if (const int count = clicks.take(now)) finishClicks(count, timeSynced);
}

cucu::Frame wifiResetScreen(int seconds) {
  cucu::Frame frame;
  frame.center(0, "¿Borrar el WiFi?");
  frame.center(2, "Mantén presionado");
  frame.center(3, std::to_string(seconds));
  return frame;
}

// Pulsación corta de BOOT: prueba de caracteres y estado de la red.
cucu::Frame infoScreen(const net::Status& status) {
  cucu::Frame frame;
  frame.put(0, 0, "áéíóú ñ ü ¿? ¡! ° ♥");
  frame.put(1, 0, status.connected ? "WiFi conectado" : "Sin WiFi");
  frame.put(2, 0, status.connected ? status.ip : status.portalOpen ? net::PORTAL_SSID : "");
  frame.put(3, 0, status.timeSynced ? "Hora sincronizada" : "Sin hora");
  return frame;
}

// En la noche los mensajes no suenan, y si la pantalla está apagada esperan a la mañana.
// minute: -1 si todavía no hay hora.
void updateMessages(bool alarmActive, bool night, bool dark, int minute) {
  const uint32_t now = millis();
  if (celebrating && (alarmActive || now - celebrationSince >= MESSAGE_FIXED_MS)) celebrating = false;
  if (alarmActive) {  // la alarma tiene prioridad: el mensaje espera su minuto completo
    messageSince = now;
    return;
  }
  if ((menu::isOpen() && !menu::watchingPomodoro()) || clicks.pending() || notice::visible() || celebrating ||
      (messageFixed && now - messageSince < MESSAGE_FIXED_MS)) return;
  // Suena también de noche o en silencio: alguien eligió esa hora.
  if (extras::takeAlert(today, minute, celebrated)) {
    menu::close();
    backToClock();
    celebrating = true;
    celebrationSince = now;
    return sound::play(sound::Melody::Celebration);
  }
  std::string text;
  bool quiet = false;
  if (!(night && dark) && messages::takeNext(text, quiet)) {
    menu::close();
    backToClock();
    messageFixed = true;
    messageSince = now;
    if (!night && !quiet && !settings::silent()) {
      sound::play(melodies::notesOf(settings::get().messageMelody), false, sound::Melody::Message);
    }
  } else if (messageFixed) {
    messageFixed = false;
    rotation.restart(now);
  }
}

cucu::Frame compose(const net::Status& status, const tm& local, const input::State& keys, const alarm_clock::Snapshot& alarm) {
  if (keys.secondsToWifiReset >= 0) return wifiResetScreen(keys.secondsToWifiReset);
  if (alarm.active())
    return cucu::alarmScreen(cucu::paginate(alarm.text), alarm.hour, alarm.minute, alarm.elapsedMs);
  if (infoVisible) return infoScreen(status);
  if (notice::visible()) return notice::frame();
  if (celebrating) return cucu::countdownScreen(celebrated, celebrated.date);
  if (menu::isOpen()) return menu::screen(status);
  if (messageFixed) return cucu::messageScreen(lastMessage, millis() - messageSince, lastUnread, lastReplied);
  if (!status.timeSynced) {  // nunca se muestra una hora sin confirmar por NTP
    return status.portalOpen ? cucu::portalScreen(net::PORTAL_SSID, net::PORTAL_IP)
                             : cucu::waitingScreen(status.connected, status.hasCredentials);
  }
  const uint32_t now = millis();
  const cucu::Weather weather = cloud::weather();
  switch (rotation.update(now, cucu::isFresh(weather, now), cucu::messageRotationMs(lastMessage), countdowns.size())) {
    case cucu::Screen::Weather: return cucu::weatherScreen(weather);
    case cucu::Screen::Message: return cucu::messageScreen(lastMessage, rotation.elapsed(now), lastUnread, lastReplied);
    case cucu::Screen::Countdown: return cucu::countdownScreen(countdowns[rotation.countdown()], today);
    case cucu::Screen::Clock: break;
  }
  const std::string pomodoro = menu::pomodoroSummary();
  return cucu::clockScreen(local, status.connected,
                           !pomodoro.empty() ? pomodoro : settings::silent() ? "Mensajes sin sonido" : "");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  setenv("TZ", cucu::TIMEZONE, 1);
  tzset();
  sound::begin();
  input::begin();
  messages::begin();
  melodies::begin();
  extras::begin();
  alarm_clock::begin(!settings::begin());
  loadLastMessage();
  net::begin();
  cloud::begin();
  display::begin();
  enableLoopWDT();  // reinicia la placa si la pantalla se queda pegada
}

void loop() {
  const input::State keys = input::poll();
  if (keys.wifiReset) net::forgetWifi();
  if (keys.shortPress) {
    infoVisible = !infoVisible;
    infoSince = millis();
  }
  if (infoVisible && millis() - infoSince >= INFO_MS) infoVisible = false;
  const net::Status status = net::status();
  if (status.timeSynced) alarm_clock::update();

  const time_t utc = time(nullptr);
  tm local;
  localtime_r(&utc, &local);
  today = {local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
  countdowns = extras::countdowns(today);
  const cucu::Settings config = settings::get();
  const int minute = local.tm_hour * 60 + local.tm_min;
  const bool night = status.timeSynced && cucu::isNight(config, minute);
  const bool dark = status.timeSynced && cucu::isDark(config, utc, minute);
  const bool lit = !dark || alarm_clock::snapshot().active() || messageFixed || celebrating || infoVisible || menu::isOpen();
  handleKnob(keys, lit, status.timeSynced, cucu::isFresh(cloud::weather(), millis()));
  const alarm_clock::Snapshot alarm = alarm_clock::snapshot();
  menu::updatePomodoro(alarm.active());
  updateMessages(alarm.active(), night, dark, status.timeSynced ? minute : -1);

  display::show(compose(status, local, keys, alarm));
  display::backlight(!dark || alarm.active() || messageFixed || celebrating || infoVisible || awake ||
                     notice::visible() || menu::isOpen() || keys.secondsToWifiReset >= 0);
  delay(20);
}
