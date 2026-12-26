#pragma once
#include <ArduinoJson.h>

namespace https {
// GET con certificado validado (cadena, dominio y fechas). Requiere la hora ya
// sincronizada. Devuelve true solo con un 200 y JSON válido.
bool getJson(const char* host, const String& path, JsonDocument& out);
}  // namespace https
