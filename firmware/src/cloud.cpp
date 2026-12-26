#include "cloud.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>

#include "https.h"
#include "messages.h"
#include "net.h"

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
constexpr uint32_t POLL_RETRY_MAX_MS = 60UL * 1000;

// Valores iniciales; en la fase 5 vendrán de la web.
constexpr const char* CITY = "Putaendo";
constexpr double LATITUDE = -32.62642;
constexpr double LONGITUDE = -70.7184;

SemaphoreHandle_t mutex;
cucu::Weather current;

// ---------- Clima ----------

bool fetchWeather() {
  char path[260];
  snprintf(path, sizeof(path),
           "/v1/forecast?latitude=%.5f&longitude=%.5f&current=temperature_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&timezone=auto&forecast_days=1",
           LATITUDE, LONGITUDE);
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
  strlcpy(weather.city, CITY, sizeof(weather.city));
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
  if (started && millis() - last < wait) return;
  started = true;
  if (fetchWeather()) {
    wait = WEATHER_EVERY_MS;
    retry = WEATHER_RETRY_MIN_MS;
  } else {
    wait = retry;
    retry = std::min(retry * 2, WEATHER_RETRY_MAX_MS);
  }
  last = millis();
}

// ---------- Mensajes ----------

bool configured() { return SUPABASE_HOST[0] != '\0'; }

bool poll(https::Session& supabase) {
  const https::Session::Headers device = {{"x-device-id", DEVICE_ID}, {"x-device-token", DEVICE_TOKEN}};
  const String path = String("/functions/v1/pull?wait=50&messages=") + (messages::isFull() ? "0" : "1");
  const https::Response response = supabase.get(path, 60000, device);
  JsonDocument doc;
  if (response.status != 200 || deserializeJson(doc, response.body)) return false;

  const JsonObjectConst message = doc["message"];
  if (message.isNull()) return true;
  const char* id = message["id"] | "";
  const std::string text = message["text"] | "";
  const messages::Received result = messages::receive(id, cucu::toLcd(text));
  if (result == messages::Received::Failed) {
    Serial.println("Mensaje: no se pudo guardar");
    return false;
  }
  if (result == messages::Received::Full) return true;
  Serial.println(result == messages::Received::Stored ? "Mensaje guardado" : "Mensaje repetido");
  // Si este ACK se pierde, el servidor lo repite y se descarta como duplicado.
  return supabase.post("/functions/v1/ack", String("{\"message_id\":\"") + id + "\"}", 15000, device).status == 200;
}

void run(void*) {
  static https::Session supabase(SUPABASE_HOST);
  uint32_t retry = 2000;
  for (;;) {
    const net::Status status = net::status();
    if (!status.connected || !status.timeSynced) {  // los certificados necesitan la hora
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    updateWeather();
    if (!configured()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    } else if (poll(supabase)) {
      retry = 2000;
      vTaskDelay(pdMS_TO_TICKS(POLL_GAP_MS));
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
