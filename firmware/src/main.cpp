// Cucú: reloj de mesa. Este núcleo solo dibuja y lee la entrada; la red va en net.cpp y cloud.cpp.
#include <Arduino.h>

#include <ctime>

#include "alarm.h"
#include "cloud.h"
#include "display.h"
#include "input.h"
#include "messages.h"
#include "net.h"
#include "pages.h"
#include "rotation.h"
#include "screens.h"
#include "settings.h"
#include "sound.h"

namespace {

constexpr uint32_t INFO_MS = 15000;

constexpr uint32_t MESSAGE_FIXED_MS = 60000;

cucu::Rotation rotation;
cucu::Pages lastMessage;
bool messageFixed = false;  // recién llegado: no rota
uint32_t messageSince = 0;
bool infoVisible = false;
uint32_t infoSince = 0;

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
void updateMessages(bool alarmActive, bool night, bool dark) {
  const uint32_t now = millis();
  if (alarmActive) {  // la alarma tiene prioridad: el mensaje espera su minuto completo
    messageSince = now;
    return;
  }
  if (messageFixed && now - messageSince < MESSAGE_FIXED_MS) return;
  std::string text;
  bool quiet = false;
  if (!(night && dark) && messages::takeNext(text, quiet)) {
    lastMessage = cucu::paginate(text);
    messageFixed = true;
    messageSince = now;
    if (!night && !quiet) sound::play(sound::Melody::Message);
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
  if (messageFixed) return cucu::messageScreen(lastMessage, millis() - messageSince);
  if (!status.timeSynced) {  // nunca se muestra una hora sin confirmar por NTP
    return status.portalOpen ? cucu::portalScreen(net::PORTAL_SSID, net::PORTAL_IP)
                             : cucu::waitingScreen(status.connected, status.hasCredentials);
  }
  const uint32_t now = millis();
  const cucu::Weather weather = cloud::weather();
  switch (rotation.update(now, cucu::isFresh(weather, now), cucu::messageRotationMs(lastMessage))) {
    case cucu::Screen::Weather: return cucu::weatherScreen(weather);
    case cucu::Screen::Message: return cucu::messageScreen(lastMessage, rotation.elapsed(now));
    case cucu::Screen::Clock: break;
  }
  return cucu::clockScreen(local, status.connected);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  setenv("TZ", cucu::TIMEZONE, 1);
  tzset();
  sound::begin();
  input::begin();
  messages::begin();
  alarm_clock::begin(!settings::begin());
  lastMessage = cucu::paginate(messages::last());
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
  const alarm_clock::Snapshot alarm = alarm_clock::snapshot();

  const time_t utc = time(nullptr);
  tm local;
  localtime_r(&utc, &local);
  const cucu::Settings config = settings::get();
  const int minute = local.tm_hour * 60 + local.tm_min;
  const bool night = status.timeSynced && cucu::isNight(config, minute);
  const bool dark = status.timeSynced && cucu::isDark(config, utc, minute);
  updateMessages(alarm.active(), night, dark);

  display::show(compose(status, local, keys, alarm));
  display::backlight(!dark || alarm.active() || messageFixed || infoVisible || keys.secondsToWifiReset >= 0);
  delay(20);
}
