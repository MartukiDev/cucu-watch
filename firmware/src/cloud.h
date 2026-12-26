#pragma once
#include "screens.h"

// Clima y sincronización con Supabase, en su propia tarea.
namespace cloud {
void begin();
cucu::Weather weather();
}  // namespace cloud
