#pragma once

// Única puerta de entrada física. Hoy lee el botón BOOT de la placa; el
// encoder se agregará aquí (pines ya reservados en pins.h).
namespace input {

struct State {
  bool shortPress = false;       // se soltó recién, sin llegar a borrar
  int secondsToWifiReset = -1;   // cuenta regresiva mientras se mantiene
  bool wifiReset = false;        // verdadero una sola vez, a los 5 s
};

void begin();
State poll();

}  // namespace input
