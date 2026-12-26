#include "cloud.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "alarm.h"
#include "https.h"
#include "messages.h"
#include "net.h"
#include "settings.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "Falta src/secrets.h: el reloj no recibirá mensajes. Copia src/secrets.example.h."
#define SUPABASE_HOST ""
#define DEVICE_ID ""
#define DEVICE_TOKEN ""
#endif

namespace cloud {
namespace {

constexpr uint32_t WEATHER_EVERY_MS = 20UL * 60 * 1000;
constexpr uint32_t WEATHER_RETRY_MIN_MS = 60UL * 1000;
constexpr uint32_t WEATHER_RETRY_MAX_MS = 15UL * 60 * 1000;
constexpr uint32_t POLL_GAP_MS = 1000;
constexpr uint32_t POLL_RETRY_MIN_MS = 2000;
constexpr uint32_t POLL_RETRY_MAX_MS = 60UL * 1000;

SemaphoreHandle_t mutex;
cucu::Weather current;

// ---------- Clima ----------

bool fetchWeather(const cucu::Settings& place) {
  char path[260];
  snprintf(path, sizeof(path),
           "/v1/forecast?latitude=%.5f&longitude=%.5f&current=temperature_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&timezone=auto&forecast_days=1",
           place.latitude, place.longitude);
  https::Session session("api.open-meteo.com");
  const https::Response response = session.get(path, 10000);
  JsonDocument doc;
  if (response.status != 200 || deserializeJson(doc, response.body)) return false;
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
  strlcpy(weather.city, place.city, sizeof(weather.city));
  weather.now = lroundf(now.as<float>());
  weather.code = code.as<int>();
  weather.min = lroundf(min.as<float>());
  weather.max = lroundf(max.as<float>());
  weather.rain = lroundf(rain.as<float>());
  weather.fetchedAt = millis();
  weather.valid = true;
  xSemaphoreTake(mutex, portMAX_DELAY);
  current = weather;
  xSemaphoreGive(mutex);
  Serial.printf("Clima: %d grados, codigo %d\n", weather.now, weather.code);
  return true;
}

void updateWeather() {
  static bool started = false;
  static uint32_t last = 0, wait = 0, retry = WEATHER_RETRY_MIN_MS;
  static double latitude = 0, longitude = 0;
  const cucu::Settings place = settings::get();
  if (place.latitude != latitude || place.longitude != longitude) {  // cambió la ciudad
    latitude = place.latitude;
    longitude = place.longitude;
    started = false;
    retry = WEATHER_RETRY_MIN_MS;
    xSemaphoreTake(mutex, portMAX_DELAY);
    current.valid = false;
    xSemaphoreGive(mutex);
  }
  if (started && millis() - last < wait) return;
  started = true;
  if (fetchWeather(place)) {
    wait = WEATHER_EVERY_MS;
    retry = WEATHER_RETRY_MIN_MS;
  } else {
    wait = retry;
    retry = std::min(retry * 2, WEATHER_RETRY_MAX_MS);
  }
  last = millis();
}

// ---------- Supabase ----------

constexpr int MAX_WAIT_S = 50;
constexpr int RINGING_WAIT_S = 3;    // para avisar pronto cuando deja de sonar
constexpr int ALARM_MARGIN_S = 3;    // la espera termina antes de la próxima alarma
constexpr int WEATHER_MARGIN_S = 30;  // pedir el clima ocupa la tarea varios segundos
const https::Session::Headers DEVICE = {{"x-device-id", DEVICE_ID}, {"x-device-token", DEVICE_TOKEN}};

String alarmEvent;           // id de la alarma informada y aún no cerrada
uint32_t eventSerial = 0;    // a qué alarma corresponde
uint32_t reportedSerial = 0;

bool configured() { return SUPABASE_HOST[0] != '\0'; }

// Informa a la web que una alarma empezó o dejó de sonar. false: reintentar.
bool reportAlarm(https::Session& supabase, const alarm_clock::Snapshot& alarm) {
  constexpr const char* PATH = "/functions/v1/alarm";
  if (!alarmEvent.isEmpty() && (!alarm.ringing() || alarm.serial != eventSerial)) {
    if (supabase.post(PATH, "{\"ended\":\"" + alarmEvent + "\"}", 10000, DEVICE).status <= 0) return false;
    alarmEvent = "";
  }
  if (alarm.ringing() && alarm.serial != reportedSerial) {
    const String body = String("{\"reminder_id\":\"") + alarm.reminderId.c_str() + "\",\"occurrence\":\"" +
                        alarm.occurrence.c_str() + "\"}";
    const https::Response response = supabase.post(PATH, body, 10000, DEVICE);
    if (response.status <= 0) return false;
    reportedSerial = eventSerial = alarm.serial;
    JsonDocument doc;
    if (response.status == 200 && !deserializeJson(doc, response.body)) alarmEvent = doc["id"] | "";
  }
  return true;
}

bool isNightNow() {
  const time_t now = time(nullptr);
  tm local;
  localtime_r(&now, &local);
  return cucu::isNight(settings::get(), local.tm_hour * 60 + local.tm_min);
}

bool receiveMessage(https::Session& supabase, JsonObjectConst message) {
  const char* id = message["id"] | "";
  const std::string text = message["text"] | "";
  const messages::Received result = messages::receive(id, cucu::toLcd(text), isNightNow());
  if (result == messages::Received::Failed) {
    Serial.println("Mensaje: no se pudo guardar");
    return false;
  }
  if (result == messages::Received::Full) return true;
  Serial.println(result == messages::Received::Stored ? "Mensaje guardado" : "Mensaje repetido");
  // Si este ACK se pierde, el servidor lo repite y se descarta como duplicado.
  return supabase.post("/functions/v1/ack", String("{\"message_id\":\"") + id + "\"}", 15000, DEVICE).status == 200;
}

bool parseTime(const char* text, int& hour, int& minute) {
  return sscanf(text, "%2d:%2d", &hour, &minute) == 2 && hour >= 0 && hour < 24 && minute >= 0 && minute < 60;
}

void receiveSettings(JsonObjectConst item) {
  cucu::Settings next = settings::get();
  const std::string city = item["city"] | "";  // "Putaendo, Región de..." -> "Putaendo"
  if (!city.empty()) strlcpy(next.city, city.substr(0, city.find(',')).c_str(), sizeof(next.city));
  next.latitude = item["latitude"] | next.latitude;
  next.longitude = item["longitude"] | next.longitude;
  int hour, minute;
  if (parseTime(item["night_start"] | "", hour, minute)) next.nightStart = hour * 60 + minute;
  if (parseTime(item["night_end"] | "", hour, minute)) next.nightEnd = hour * 60 + minute;
  next.nightDisplayOff = item["night_display_off"] | next.nightDisplayOff;
  next.displayOn = item["display_on"] | next.displayOn;
  next.displayOnAt = item["display_on_at"] | 0u;
  settings::set(next);
}

void receiveReminders(JsonObjectConst sync) {
  std::vector<cucu::Reminder> reminders;
  for (JsonObjectConst item : sync["reminders"].as<JsonArrayConst>()) {
    cucu::Reminder r;
    r.id = item["id"] | "";
    r.text = cucu::toLcd(item["text"] | "");
    int hour = 0, minute = 0;
    if (!cucu::parseDate(item["date"] | "", r.date) || !cucu::parseRepeat(item["repeat"] | "", r.repeat) ||
        !parseTime(item["time"] | "", hour, minute)) {
      Serial.println("Recordatorio ilegible, se omite");
      continue;
    }
    r.hour = hour;
    r.minute = minute;
    r.weekdays = item["weekdays"] | 0;
    r.since = item["since"] | 0u;
    reminders.push_back(std::move(r));
  }
  alarm_clock::sync(std::move(reminders), sync["version"] | 0u);
}

bool poll(https::Session& supabase, int waitSeconds) {
  const String path = String("/functions/v1/pull?wait=") + waitSeconds + "&v=" + alarm_clock::version() +
                      "&messages=" + (messages::isFull() ? "0" : "1");
  const https::Response response = supabase.get(path, (waitSeconds + 10) * 1000, DEVICE);
  JsonDocument doc;
  if (response.status != 200 || deserializeJson(doc, response.body)) return false;

  if (!alarmEvent.isEmpty() && alarmEvent == (doc["stop"] | "") && alarm_clock::snapshot().serial == eventSerial)
    alarm_clock::silence();
  if (doc["sync"].is<JsonObjectConst>()) {
    receiveSettings(doc["sync"]["settings"]);  // antes: receiveReminders guarda la versión
    receiveReminders(doc["sync"]);
  }
  if (doc["message"].is<JsonObjectConst>()) return receiveMessage(supabase, doc["message"]);
  return true;
}

void run(void*) {
  static https::Session supabase(SUPABASE_HOST);
  uint32_t retry = POLL_RETRY_MIN_MS;
  for (;;) {
    const net::Status status = net::status();
    if (!status.connected || !status.timeSynced) {  // los certificados necesitan la hora
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    const alarm_clock::Snapshot alarm = alarm_clock::snapshot();
    const int next = alarm_clock::secondsToNext(MAX_WAIT_S + ALARM_MARGIN_S);
    if (!alarm.ringing() && next > WEATHER_MARGIN_S) updateWeather();
    if (!configured()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    bool ok = reportAlarm(supabase, alarm);
    if (ok && !alarm.ringing() && next <= ALARM_MARGIN_S) {  // por sonar: deja libre la conexión
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    ok = ok && poll(supabase, alarm.ringing() ? RINGING_WAIT_S : next - ALARM_MARGIN_S);
    if (ok) {
      retry = POLL_RETRY_MIN_MS;
      vTaskDelay(pdMS_TO_TICKS(alarm.ringing() ? 50 : POLL_GAP_MS));
    } else {
      vTaskDelay(pdMS_TO_TICKS(retry));
      retry = std::min(retry * 2, POLL_RETRY_MAX_MS);
    }
  }
}

}  // namespace

void begin() {
  mutex = xSemaphoreCreateMutex();
  // Validar una cadena de certificados ocupa la CPU varios segundos. En el núcleo 0
  // dispararía el watchdog; en el 1 se turna con loop(), que tiene la misma prioridad.
  xTaskCreatePinnedToCore(run, "nube", 12288, nullptr, 1, nullptr, 1);
}

cucu::Weather weather() {
  xSemaphoreTake(mutex, portMAX_DELAY);
  const cucu::Weather copy = current;
  xSemaphoreGive(mutex);
  return copy;
}

}  // namespace cloud
