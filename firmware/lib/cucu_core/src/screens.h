#pragma once
#include <cstdint>
#include <ctime>
#include <string>

#include "lcd_text.h"

namespace cucu {

// Chile continental. Cambia a las 24:00 del primer sábado de abril y de septiembre.
constexpr const char* TIMEZONE = "<-04>4<-03>,M9.1.6/24,M4.1.6/24";

struct Weather {
  char city[41] = "";
  int code = -1;  // código WMO
  int now = 0;
  int min = 0;
  int max = 0;
  int rain = 0;  // probabilidad, en %
  uint32_t fetchedAt = 0;  // millis()
  bool valid = false;
};

constexpr uint32_t WEATHER_MAX_AGE_MS = 90UL * 60 * 1000;
bool isFresh(const Weather& weather, uint32_t nowMs);
const char* weatherLabel(int wmoCode);

Frame clockScreen(const tm& local, bool online, const std::string& note = "");
std::string dayAndMonth(int day, int month);  // "31 de diciembre"
Frame weatherScreen(const Weather& weather);
Frame waitingScreen(bool wifiConnected, bool hasCredentials);
Frame portalScreen(const char* ssid, const char* ip);

}  // namespace cucu
