#pragma once

// Única puerta de entrada física: botón BOOT de la placa y encoder.
namespace input {

struct State {
  // BOOT
  bool shortPress = false;       // se soltó recién, sin llegar a borrar
  int secondsToWifiReset = -1;   // cuenta regresiva mientras se mantiene
  bool wifiReset = false;        // verdadero una sola vez, a los 5 s
  // Encoder
  int turn = 0;                  // clics desde la última lectura; positivo: derecha
  bool fastTurn = false;
  bool knobPress = false;        // se soltó recién, antes de contar como larga
  bool knobLongPress = false;    // verdadero una sola vez, sin esperar a que lo suelten
  bool knob() const { return turn != 0 || knobPress || knobLongPress; }
};

void begin();
State poll();

}  // namespace input
