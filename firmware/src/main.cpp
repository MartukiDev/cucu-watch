// Cucú: reloj de mesa. Este núcleo solo dibuja y lee la entrada; la red va en net.cpp.
#include <Arduino.h>

#include <ctime>

#include "display.h"
#include "input.h"
#include "net.h"
#include "pins.h"
#include "rotation.h"
#include "screens.h"

namespace {

constexpr uint32_t INFO_MS = 15000;

cucu::Rotation rotation;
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

cucu::Frame compose(const net::Status& status, const input::State& keys) {
  if (keys.secondsToWifiReset >= 0) return wifiResetScreen(keys.secondsToWifiReset);
  if (infoVisible) return infoScreen(status);
  if (!status.timeSynced) {  // nunca se muestra una hora sin confirmar por NTP
    return status.portalOpen ? cucu::portalScreen(net::PORTAL_SSID, net::PORTAL_IP)
                             : cucu::waitingScreen(status.connected, status.hasCredentials);
  }
  const uint32_t now = millis();
  if (rotation.update(now, cucu::isFresh(status.weather, now)) == cucu::Screen::Weather)
    return cucu::weatherScreen(status.weather);
  const time_t utc = time(nullptr);
  tm local;
  localtime_r(&utc, &local);
  return cucu::clockScreen(local, status.connected);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  setenv("TZ", cucu::TIMEZONE, 1);
  tzset();
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  input::begin();
  net::begin();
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
  display::show(compose(net::status(), keys));
  delay(20);
}
