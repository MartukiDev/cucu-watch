#include "screens.h"

#include <cstdio>

namespace cucu {

namespace {
const char* const DAYS[] = {"Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado"};
const char* const MONTHS[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
                              "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
std::string degrees(int value) { return std::to_string(value) + "°"; }
}  // namespace

bool isFresh(const Weather& weather, uint32_t nowMs) {
  return weather.valid && nowMs - weather.fetchedAt < WEATHER_MAX_AGE_MS;
}

const char* weatherLabel(int code) {
  switch (code) {
    case 0: return "Despejado";
    case 1: return "Casi despejado";
    case 2: return "Parcialmente nublado";
    case 3: return "Nublado";
    case 45: case 48: return "Niebla";
    case 51: case 53: case 55: return "Llovizna";
    case 56: case 57: return "Llovizna helada";
    case 61: return "Lluvia débil";
    case 63: return "Lluvia";
    case 65: return "Lluvia fuerte";
    case 66: case 67: return "Lluvia helada";
    case 71: case 73: case 75: case 77: return "Nieve";
    case 80: case 81: case 82: return "Chubascos";
    case 85: case 86: return "Chubascos de nieve";
    case 95: case 96: case 99: return "Tormenta eléctrica";
    default: return "";
  }
}

std::string dayAndMonth(int day, int month) { return std::to_string(day) + " de " + MONTHS[(month + 11) % 12]; }

Frame clockScreen(const tm& local, bool online, const std::string& note) {
  Frame frame;
  char time[6];
  snprintf(time, sizeof(time), "%02u:%02u", static_cast<unsigned>(local.tm_hour) % 24,
           static_cast<unsigned>(local.tm_min) % 60);
  frame.center(0, time);
  if (!online) frame.right(0, "x");
  frame.center(1, note);
  frame.center(2, DAYS[local.tm_wday % 7]);
  frame.center(3, dayAndMonth(local.tm_mday, local.tm_mon + 1));
  return frame;
}

Frame weatherScreen(const Weather& weather) {
  Frame frame;
  // Solo la localidad: "Putaendo, Región de..." -> "Putaendo".
  std::string city(weather.city);
  city = toLcd(city.substr(0, city.find(',')));
  frame.putEncoded(0, 0, city.substr(0, LCD_COLS - 6));
  frame.right(0, degrees(weather.now));
  frame.put(1, 0, weatherLabel(weather.code));
  frame.put(2, 0, "Mín " + degrees(weather.min) + "  Máx " + degrees(weather.max));
  frame.put(3, 0, "Lluvia " + std::to_string(weather.rain) + "%");
  return frame;
}

Frame waitingScreen(bool wifiConnected, bool hasCredentials) {
  Frame frame;
  frame.center(0, "Cucú ♥");
  frame.center(2, "Esperando la hora");
  frame.center(3, wifiConnected ? "WiFi conectado" : hasCredentials ? "Buscando WiFi..." : "Falta el WiFi");
  return frame;
}

Frame portalScreen(const char* ssid, const char* ip) {
  Frame frame;
  frame.put(0, 0, "Configura el WiFi");
  frame.put(1, 0, std::string("Red: ") + ssid);
  frame.put(2, 0, "Luego abre:");
  frame.put(3, 0, ip);
  return frame;
}

}  // namespace cucu
