#include "net.h"

#include <Arduino.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_sntp.h>

#include <atomic>
#include <cmath>

#include "https.h"
#include "wifi_policy.h"

namespace net {
namespace {

using cucu::WifiPolicy;

constexpr uint32_t WEATHER_EVERY_MS = 20UL * 60 * 1000;
constexpr uint32_t WEATHER_RETRY_MIN_MS = 60UL * 1000;
constexpr uint32_t WEATHER_RETRY_MAX_MS = 15UL * 60 * 1000;

// Valores iniciales; en la fase 5 vendrán de la web.
constexpr const char* CITY = "Putaendo";
constexpr double LATITUDE = -32.62642;
constexpr double LONGITUDE = -70.7184;

SemaphoreHandle_t mutex;
Status shared;
std::atomic<bool> forgetRequested{false};
std::atomic<bool> timeSynced{false};

WifiPolicy policy;
DNSServer dns;
WebServer web(80);
String ssid, password;
String networkOptions;
uint32_t savedAt = 0;  // distinto de 0: hay una red nueva por aplicar
bool sntpStarted = false;

template <typename F>
void withStatus(F change) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  change(shared);
  xSemaphoreGive(mutex);
}

// ---------- Red guardada ----------

void loadCredentials() {
  Preferences prefs;
  if (!prefs.begin("wifi", true)) return;  // primer arranque: aún no existe
  ssid = prefs.getString("ssid", "");
  password = prefs.getString("password", "");
  prefs.end();
}

void storeCredentials() {
  Preferences prefs;
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("password", password);
  prefs.end();
}

void eraseCredentials() {
  Preferences prefs;
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.end();
  ssid = password = "";
}

// ---------- Portal ----------

const char PAGE_START[] PROGMEM = R"(<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Cucú</title><style>
body{font:18px system-ui;max-width:22rem;margin:2rem auto;padding:0 1.25rem;color:#171717}
label{display:block;margin:1.25rem 0 .4rem}
input,button{font:inherit;width:100%;box-sizing:border-box;padding:.75rem;border-radius:.6rem;border:1px solid #999}
button{margin-top:1.75rem;background:#171717;color:#fff;border:0}</style></head><body><h1>Cucú</h1>)";

String escapeHtml(String text) {
  text.replace("&", "&amp;");
  text.replace("<", "&lt;");
  text.replace("\"", "&quot;");
  return text;
}

void sendPage(int status, const String& body) {
  web.sendHeader("Cache-Control", "no-store");
  web.send(status, "text/html; charset=utf-8", String(FPSTR(PAGE_START)) + body + "</body></html>");
}

void sendForm(int status = 200, const char* error = "") {
  sendPage(status, String("<p>Elige la red WiFi que usará el reloj.</p><p role='alert'>") + error +
    "</p><form action='/save' method='post'><label for='s'>Red</label>"
    "<input id='s' name='ssid' list='n' maxlength='32' required autocapitalize='off' autocomplete='off'>"
    "<datalist id='n'>" + networkOptions + "</datalist><label for='p'>Contraseña</label>"
    "<input id='p' name='password' type='password' maxlength='63'><button>Guardar y conectar</button></form>");
}

void handleSave() {
  const String newSsid = web.arg("ssid");
  const String newPassword = web.arg("password");
  if (newSsid.isEmpty() || newSsid.length() > 32) return sendForm(400, "Escribe el nombre de la red.");
  if (!newPassword.isEmpty() && (newPassword.length() < 8 || newPassword.length() > 63))
    return sendForm(400, "La contraseña debe tener entre 8 y 63 caracteres.");
  ssid = newSsid;
  password = newPassword;
  storeCredentials();
  savedAt = millis() | 1;
  sendPage(200, "<p>Listo. El reloj se está conectando.</p>"
                "<p>Si en un minuto vuelve a aparecer la red Cucu-Setup, revisa la contraseña.</p>");
}

void openPortal() {
  Serial.println("Portal abierto");
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);  // STA solo para listar redes
  networkOptions = "";
  const int found = WiFi.scanNetworks();
  for (int i = 0; i < found && i < 20; ++i)
    networkOptions += "<option value=\"" + escapeHtml(WiFi.SSID(i)) + "\">";
  WiFi.scanDelete();
  WiFi.mode(WIFI_AP);
  const IPAddress ip(192, 168, 4, 1);
  WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
  WiFi.softAP(PORTAL_SSID);
  dns.start(53, "*", ip);
  web.begin();
}

void closePortal() {
  Serial.println("Portal cerrado");
  web.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
}

// ---------- Hora y clima ----------

void startSntp() {
  sntpStarted = true;
  sntp_set_time_sync_notification_cb([](timeval*) { timeSynced = true; });
  configTzTime(cucu::TIMEZONE, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
}

bool fetchWeather() {
  char path[260];
  snprintf(path, sizeof(path),
           "/v1/forecast?latitude=%.5f&longitude=%.5f&current=temperature_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&timezone=auto&forecast_days=1",
           LATITUDE, LONGITUDE);
  JsonDocument doc;
  if (!https::getJson("api.open-meteo.com", path, doc)) return false;
  const JsonVariantConst now = doc["current"]["temperature_2m"];
  const JsonVariantConst code = doc["current"]["weather_code"];
  const JsonVariantConst min = doc["daily"]["temperature_2m_min"][0];
  const JsonVariantConst max = doc["daily"]["temperature_2m_max"][0];
  const JsonVariantConst rain = doc["daily"]["precipitation_probability_max"][0];
  if (!now.is<float>() || !code.is<int>() || !min.is<float>() || !max.is<float>() || !rain.is<float>()) {
    Serial.println("Clima: respuesta incompleta");
    return false;
  }
  cucu::Weather weather;
  strlcpy(weather.city, CITY, sizeof(weather.city));
  weather.now = lroundf(now.as<float>());
  weather.code = code.as<int>();
  weather.min = lroundf(min.as<float>());
  weather.max = lroundf(max.as<float>());
  weather.rain = lroundf(rain.as<float>());
  weather.fetchedAt = millis();
  weather.valid = true;
  withStatus([&](Status& s) { s.weather = weather; });
  Serial.printf("Clima: %d grados, codigo %d\n", weather.now, weather.code);
  return true;
}

void updateWeather() {
  static bool started = false;
  static uint32_t last = 0;
  static uint32_t wait = 0;
  static uint32_t retry = WEATHER_RETRY_MIN_MS;
  if (started && millis() - last < wait) return;
  started = true;
  if (fetchWeather()) {
    wait = WEATHER_EVERY_MS;
    retry = WEATHER_RETRY_MIN_MS;
  } else {
    wait = retry;
    retry = min(retry * 2, WEATHER_RETRY_MAX_MS);
  }
  last = millis();
}

// ---------- Tarea ----------

void run(void*) {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);  // los reintentos los decide WifiPolicy
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    const auto reason = static_cast<wifi_err_reason_t>(info.wifi_sta_disconnected.reason);
    if (reason != WIFI_REASON_ASSOC_LEAVE)  // 8: desconexión pedida por nosotros
      Serial.printf("WiFi: motivo %d (%s)\n", reason, WiFi.disconnectReasonName(reason));
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA);
  loadCredentials();
  policy.begin(millis(), !ssid.isEmpty());

  web.on("/", HTTP_GET, [] { sendForm(); });
  web.on("/save", HTTP_POST, handleSave);
  web.onNotFound([] {
    web.sendHeader("Location", String("http://") + PORTAL_IP + "/");
    web.send(302);
  });

  bool wasConnected = false;
  for (;;) {
    if (forgetRequested.exchange(false)) {
      if (policy.portalOpen()) closePortal();
      eraseCredentials();
      savedAt = 0;
      WiFi.disconnect();
      policy.credentialsErased(millis());
    }
    if (savedAt && millis() - savedAt > 1500) {  // deja que la respuesta llegue al teléfono
      savedAt = 0;
      closePortal();
      policy.credentialsSaved(millis());
    }

    const bool connected = !policy.portalOpen() && !ssid.isEmpty() && WiFi.status() == WL_CONNECTED;
    if (connected != wasConnected) {
      wasConnected = connected;
      Serial.println(connected ? "WiFi conectado" : "WiFi desconectado");
    }
    switch (policy.update(millis(), connected, policy.portalOpen() && WiFi.softAPgetStationNum() > 0)) {
      case WifiPolicy::Action::Connect:
        Serial.printf("Conectando a \"%s\"\n", ssid.c_str());
        WiFi.disconnect();
        WiFi.begin(ssid.c_str(), password.c_str());
        break;
      case WifiPolicy::Action::OpenPortal: openPortal(); break;
      case WifiPolicy::Action::ClosePortal: closePortal(); break;
      case WifiPolicy::Action::None: break;
    }
    if (policy.portalOpen()) {
      dns.processNextRequest();
      web.handleClient();
    }

    withStatus([&](Status& s) {
      s.connected = connected;
      s.hasCredentials = !ssid.isEmpty();
      s.portalOpen = policy.portalOpen();
      s.timeSynced = timeSynced;
      strlcpy(s.ip, connected ? WiFi.localIP().toString().c_str() : "", sizeof(s.ip));
    });

    if (connected) {
      if (!sntpStarted) startSntp();
      if (timeSynced) updateWeather();  // el certificado necesita la hora
    }
    vTaskDelay(pdMS_TO_TICKS(policy.portalOpen() ? 5 : 100));
  }
}

}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(run, "red", 12288, nullptr, 1, nullptr, 0);
}

Status status() {
  Status copy;
  withStatus([&](Status& s) { copy = s; });
  return copy;
}

void forgetWifi() { forgetRequested = true; }

}  // namespace net
