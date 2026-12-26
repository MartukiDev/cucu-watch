#include "https.h"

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

bool Session::connect() {
  if (client_.connected()) return true;
  client_.stop();
  client_.setCACertBundle(caBundle);
  client_.setHandshakeTimeout(30);
  if (!client_.connect(host_, 443, 10000)) {
    char reason[100] = "";
    client_.lastError(reason, sizeof(reason));
    Serial.printf("TLS %s: %s\n", host_, reason);
    return false;
  }
  if (!datesAreValid(client_.getPeerCertificate())) {
    Serial.printf("TLS %s: certificado fuera de fecha\n", host_);
    client_.stop();
    return false;
  }
  return true;
}

Response Session::request(const char* method, const String& path, const String& body, uint16_t timeoutMs,
                          Headers headers) {
  Response response;
  if (!connect() || !http_.begin(client_, host_, 443, path, true)) return response;
  http_.setReuse(true);
  http_.setTimeout(timeoutMs);
  for (const auto& header : headers) http_.addHeader(header.first, header.second);
  if (!body.isEmpty()) http_.addHeader("Content-Type", "application/json");
  response.status = http_.sendRequest(method, body);
  if (response.status > 0) response.body = http_.getString();
  http_.end();
  if (response.status <= 0) client_.stop();
  if (response.status != 200) Serial.printf("HTTP %s: %d\n", host_, response.status);
  return response;
}

}  // namespace https
