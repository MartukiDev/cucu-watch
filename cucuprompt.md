# Cucú: reloj de mesa IoT con mensajes y recordatorios

Construye el proyecto descrito abajo. Es un regalo para mi polola: un ESP32 con pantalla que muestra hora, fecha y clima, avisa recordatorios con un buzzer y recibe mensajitos que le mando desde una web.

## Antes de escribir código

1. Lee mi proyecto anterior, LoveBox, en `https://github.com/MartukiDev/14f.git`. Es **solo de lectura**: no modifiques nada ahí.
2. Este proyecto va en un repo nuevo y con un proyecto de Supabase nuevo. LoveBox sigue funcionando aparte.
3. Muéstrame un plan corto con lo que reutilizas de LoveBox, el esquema de la base de datos y las dudas que tengas. Espera mi visto bueno.
4. Trabaja por las fases del final y detente al terminar cada una para que yo pruebe.

## Qué reutilizar de LoveBox

- Firmware: conexión WiFi con portal de configuración, long-polling HTTPS, manejo del LCD y del buzzer, y **los mismos pines** de `firmware/lovebox.ino`.
- Edge Functions `pull` y `ack`, y la autenticación `x-device-id` + `x-device-token` (la BD guarda solo el SHA-256 del token).
- `lib/lcd-wrap.ts`, `components/lcd-preview.tsx` y `scripts/hash_token.js`.

## Qué cambia respecto a LoveBox

- Se elimina `ADMIN_KEY` y su proxy. La web usa Supabase Auth y políticas RLS por usuario.
- El dispositivo ya no solo espera mensajes: también sincroniza recordatorios y configuración.
- Reemplaza `setInsecure()` por validación real del certificado TLS.

## Hardware

- ESP32 DevKit (Arduino)
- LCD 20x4 I2C (dirección 0x27 o 0x3F: detectarla al arrancar)
- Buzzer pasivo
- Sin botones por ahora. Más adelante agregaré un **encoder rotatorio con pulsador**: reserva tres pines libres y seguros en el arranque, y deja la entrada aislada en un módulo propio. No implementes el encoder todavía.
- Sin RTC: la hora se toma por NTP.

## Stack web

Next.js (App Router, TypeScript), Tailwind, shadcn/ui, pnpm, Supabase (Postgres, Auth, Edge Functions) y despliegue en Vercel. Interfaz en español y pensada primero para celular.

## Usuarios y permisos

Ingreso con correo y contraseña. Son exactamente dos cuentas, creadas a mano, con el registro público desactivado.

| Acción | `emisor` (yo) | `duena` (ella) |
|---|---|---|
| Enviar mensajes al dispositivo | Sí | No |
| Ver historial de mensajes | Sí | Sí |
| Crear recordatorios y alarmas | Sí | Sí |
| Ver y editar los recordatorios de ella | Solo los que comparta | Sí |
| Ver y editar los que creé yo | Sí | Sí |
| Cambiar la configuración | Sí | Sí |
| Apagar una alarma que está sonando | Sí | Sí |

Los recordatorios de ella son **privados por defecto**, con un interruptor "Compartir". Esto se aplica con RLS, no solo ocultándolos en la interfaz. Si suena un recordatorio privado, la web me muestra a mí solo "Alarma sonando", sin el texto.

## Comportamiento del dispositivo

### Rotación de pantallas
1. **Reloj:** hora, día de la semana y fecha en español. Es la que dura más (unos 12 s).
2. **Clima:** ciudad, estado, temperatura actual, mínima, máxima y probabilidad de lluvia (unos 6 s).
3. **Último mensaje**, si hay uno (unos 6 s, o lo necesario para mostrar todas sus páginas).

### Mensajes
- Al llegar: suena una melodía propia y el mensaje queda fijo **1 minuto**. Luego entra a la rotación hasta que llegue otro.
- Primera fila para el encabezado y tres para el texto. Los mensajes largos se dividen en páginas que avanzan solas.
- Si llegan varios, se muestran en orden, sin perder ninguno.
- El último mensaje se guarda en memoria no volátil para que sobreviva a un corte de luz.
- La web muestra el estado: pendiente o entregado.

### Recordatorios y alarmas
- Una alarma es un recordatorio con texto opcional.
- Repetición: una sola vez, todos los días, ciertos días de la semana o cada año.
- Al sonar: melodía predefinida, distinta a la de mensajes, y el texto en pantalla.
- Se apaga sola a los **30 segundos** o antes desde la web. El texto sigue visible 1 minuto más.
- Tiene prioridad sobre los mensajes: si coinciden, el mensaje espera.
- El dispositivo guarda los recordatorios en memoria no volátil y calcula los horarios localmente, así **suenan aunque se caiga internet**.
- Se guardan como fecha y hora local más la regla de repetición, no como un instante UTC, para que el cambio de hora no los corra.

### Noche
- En el horario nocturno los mensajes **no suenan**. Las alarmas y recordatorios suenan siempre.
- "Apagar la pantalla de noche" es opcional. Si está activo, se apaga la luz del LCD en ese horario.
- Una alarma enciende la pantalla. Un mensaje nocturno no: se muestra fijo 1 minuto, sin sonido, cuando termina el horario.

### Sin conexión
- Si se cae el WiFi, el reloj sigue andando, se reconecta solo y muestra un indicador discreto.
- Si arranca sin internet, indica que está esperando la hora y nunca muestra una hora falsa.
- El router puede demorar más que el ESP32 en volver tras un corte: el portal de configuración debe expirar y reintentar la red guardada.

## Configuración desde la web

- **Ciudad:** buscador con la API de geocodificación de Open-Meteo. Guarda nombre, latitud y longitud. Valor inicial: Putaendo, Región de Valparaíso, Chile.
- Horario nocturno (inicio y fin). Valor inicial: 23:00 a 08:00.
- Apagar la pantalla de noche. Valor inicial: desactivado.
- Apagar o encender la pantalla ahora.

Los cambios llegan al dispositivo sin reiniciarlo.

## Páginas

- **Inicio:** estado del dispositivo (última conexión), próximo recordatorio visible para ese usuario y, si hay una alarma sonando, un botón grande para apagarla.
- **Mensajes:** historial. Para `emisor`, también el envío con vista previa del LCD 20x4 que muestre exactamente cómo se verá, incluidas las páginas.
- **Recordatorios:** crear, editar, pausar y borrar.
- **Configuración.**

## Requisitos técnicos

- El firmware no se bloquea: la red corre en una tarea FreeRTOS separada de la pantalla y el sonido. Sin `delay()` largos.
- Un solo long-poll entrega mensajes, cambios de recordatorios, cambios de configuración y la orden de apagar la alarma. Mantenlo dentro de los límites del plan gratuito de Supabase y muéstrame el cálculo de invocaciones mensuales.
- Entrega idempotente: un ACK perdido no debe repetir la melodía.
- El LCD (HD44780) no muestra UTF-8: resuelve tildes, ñ, ¿, ¡ y un corazón con la ROM y los 8 caracteres personalizados. Convierte o elimina otros emojis. La vista previa web usa las mismas reglas.
- Escribe en el LCD solo lo que cambió, para evitar parpadeo.
- Zona horaria `America/Santiago`, con cambio de hora automático.
- Clima: Open-Meteo, sin clave, cada 15 a 30 minutos. Si el dato está viejo, omite la pantalla.
- Secretos fuera del repo: `.env.local` y `secrets.h` en `.gitignore`, con archivos de ejemplo. La service role key solo vive en las Edge Functions.
- Separa la lógica pura del firmware (repeticiones, división de texto, caracteres) para probarla sin la placa.

## Fuera de alcance

Encoder, respuestas de ella desde la web, confirmación de lectura, notificaciones push, varios dispositivos y RTC.

## Fases

1. **Base:** repo, migraciones, Auth, roles y RLS, con pruebas de que `emisor` no puede leer recordatorios privados.
2. **Firmware local:** WiFi, NTP, reloj, clima y rotación.
3. **Mensajes:** web, `pull`/`ack`, melodía y vista previa.
4. **Recordatorios:** web, sincronización, repeticiones, sonido y apagado remoto.
5. **Configuración y noche.**
6. **Cierre:** pruebas de corte de WiFi y de luz, despliegue en Vercel y README con conexiones e instalación.

Cada fase termina con la lógica probada, el firmware compilando y una lista corta de lo que debo probar en la placa.
