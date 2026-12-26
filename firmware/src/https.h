#pragma once
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <initializer_list>
#include <utility>

namespace https {

struct Response {
  int status = 0;  // 0 o negativo: no hubo respuesta
  String body;
};

// Conexión con certificado validado (cadena, dominio y fechas) que se reutiliza
// entre solicitudes. Requiere la hora ya sincronizada. Usar desde una sola tarea.
class Session {
 public:
  using Headers = std::initializer_list<std::pair<const char*, const char*>>;
  explicit Session(const char* host) : host_(host) {}
  Response get(const String& path, uint16_t timeoutMs, Headers headers = {}) {
    return request("GET", path, "", timeoutMs, headers);
  }
  Response post(const String& path, const String& json, uint16_t timeoutMs, Headers headers = {}) {
    return request("POST", path, json, timeoutMs, headers);
  }

 private:
  Response request(const char* method, const String& path, const String& body, uint16_t timeoutMs, Headers headers);
  bool connect();
  const char* host_;
  WiFiClientSecure client_;
  HTTPClient http_;  // después de client_: se destruye antes y lo usa al cerrar
};

}  // namespace https
