#include "https.h"

#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ctime>
#include <tuple>

// Raíces de Mozilla incluidas en el framework.
extern const uint8_t caBundle[] asm("_binary_x509_crt_bundle_start");

namespace https {
namespace {

// El mbedTLS de Arduino se compila sin control de fechas, así que se hace aquí.
bool datesAreValid(const mbedtls_x509_crt* cert) {
  if (!cert) return false;
  const time_t now = time(nullptr);
  tm utc;
  gmtime_r(&now, &utc);
  const auto current = std::make_tuple(utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
                                       utc.tm_hour, utc.tm_min, utc.tm_sec);
  const auto at = [](const mbedtls_x509_time& t) {
    return std::make_tuple(t.year, t.mon, t.day, t.hour, t.min, t.sec);
  };
  return at(cert->valid_from) <= current && current <= at(cert->valid_to);
}

}  // namespace

bool getJson(const char* host, const String& path, JsonDocument& out) {
  WiFiClientSecure client;
  client.setCACertBundle(caBundle);
  client.setHandshakeTimeout(15);
  if (!client.connect(host, 443, 10000)) {
    char reason[100] = "";
    client.lastError(reason, sizeof(reason));
    Serial.printf("TLS %s: %s\n", host, reason);
    return false;
  }
  if (!datesAreValid(client.getPeerCertificate())) {
    Serial.printf("TLS %s: certificado fuera de fecha\n", host);
    return false;
  }
  HTTPClient http;
  http.useHTTP10(true);  // sin "chunked", para leer el JSON directo del stream
  http.setTimeout(10000);
  if (!http.begin(client, host, 443, path, true)) return false;
  const int status = http.GET();
  bool ok = false;
  if (status == HTTP_CODE_OK) {
    const DeserializationError error = deserializeJson(out, http.getStream());
    ok = !error;
    if (error) Serial.printf("JSON %s: %s\n", host, error.c_str());
  } else {
    Serial.printf("HTTP %s: %d\n", host, status);
  }
  http.end();
  return ok;
}

}  // namespace https
