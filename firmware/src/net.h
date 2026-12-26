#pragma once
#include "screens.h"

// Todo lo que usa la red corre en su propia tarea (núcleo 0).
namespace net {

constexpr const char* PORTAL_SSID = "Cucu-Setup";
constexpr const char* PORTAL_IP = "192.168.4.1";

struct Status {
  bool connected = false;
  bool hasCredentials = false;
  bool portalOpen = false;
  bool timeSynced = false;
  char ip[16] = "";
  cucu::Weather weather;
};

void begin();
Status status();     // copia segura desde cualquier tarea
void forgetWifi();   // borra la red guardada y abre el portal

}  // namespace net
