#pragma once
#include "night.h"

// Configuración vigente, en memoria no volátil. Seguro entre tareas.
namespace settings {
bool begin();  // false si aún no hay una guardada (se usan los valores iniciales)
cucu::Settings get();
void set(const cucu::Settings& next);
}  // namespace settings
