# Cucú

@AGENTS.md

Reloj de mesa con ESP32 (LCD 20x4 + buzzer pasivo) que muestra hora, clima, alarmas, recordatorios y mensajes
enviados desde una web. Es un regalo: un solo reloj y dos cuentas, `emisor` (quien regala) y `duena` (quien lo recibe).

- `cucuprompt.md`: requisitos originales y lo que quedó fuera de alcance.
- `README.md`: instalación, conexiones, pruebas, Supabase, Vercel y comportamiento ante cortes.

## Estado (27 de diciembre de 2026)

**Web publicada:** <https://cucu.martojs.cl>, en Vercel, con un subdominio del portafolio del usuario.

Las 6 fases están programadas y en `main`. La placa y el Supabase real tienen la última versión.
Las fases 1 a 5 fueron probadas por el usuario en la placa.

Encoder con menú: Reloj, Mensajes, Pomodoro y Configuración (`menu.cpp`). Probado por el usuario en la placa el 27 de
diciembre, junto con posponer, pomodoro y borrar alarmas.

Las tres entregas del encoder están desplegadas y probadas por el usuario en la placa (27 de diciembre): 1) posponer,
pomodoro y borrar alarmas; 2) respuestas desde el reloj y cuentas regresivas; 3) melodías RTTTL.

Pendiente, sin confirmar por el usuario:
- Iniciar sesión con las dos cuentas en la web publicada y mandar un mensaje. Ya se comprobó que carga con HTTPS,
  que sin sesión lleva al login y que el favicon y la imagen OG se ven.
- Desenchufar la placa, apagar el router y configurar el WiFi desde un teléfono. Solo se probaron 6 reinicios
  bruscos por USB, y salieron bien.
- Antes de regalarlo: borrar alarmas y recordatorios de prueba, y dejar la ciudad y el horario nocturno de ella.

Ideas conversadas, no implementadas:
- **Actualización por WiFi (OTA):** firmware firmado publicado en Supabase, con vuelta atrás si no se conecta. La
  partición `min_spiffs.csv` ya tiene dos espacios de 1,9 MB. La primera carga debe hacerse por USB.
- **Segundo reloj, bidireccional:** los datos ya llevan `device_id`, pero los roles y RLS suponen un solo reloj.
- Favicon simplificado: a 16 px el logo completo no se lee.

## Estructura

| Ruta | Contenido |
|---|---|
| `app/`, `components/`, `lib/` | Web: Next.js (App Router, `proxy.ts`), React, Tailwind, shadcn sobre Base UI |
| `supabase/migrations/` | Esquema, RLS y funciones SQL (`device_poll`, `current_alarm`, `set_display`) |
| `supabase/functions/` | `pull` (long-poll), `ack`, `alarm`, `settings`. Autentican al reloj con `x-device-id` y `x-device-token` |
| `firmware/lib/cucu_core/` | Lógica pura en C++17, probada en el computador |
| `firmware/src/` | Tareas: `net` (WiFi, hora, portal), `cloud` (Supabase, clima), `sound`, y la pantalla en `loop()` |
| `shared/*.json` | Casos que deben cumplir por igual TypeScript y C++ |

## Reglas que no se ven a simple vista

- **Lógica duplicada a propósito** en TypeScript y C++: texto del LCD (`lib/lcd.ts` / `lcd_text`, `pages`), repeticiones
  (`lib/reminders.ts` / `reminders`), noche (`lib/night.ts` / `night.h`) y cuentas regresivas (`countdown`). Si cambias una, cambia la otra y `shared/`.
- **Alarma y recordatorio son la misma tabla** (`reminders`). Solo la web los separa: sin texto es alarma (`lib/kinds.ts`).
- Los recordatorios de `duena` son privados por defecto. Eso lo garantiza RLS, no la interfaz. Si suena uno privado,
  `emisor` ve "Alarma sonando" sin el texto.
- Los mensajes no suenan de noche; las alarmas suenan siempre. Con la pantalla apagada de noche, los mensajes esperan.
- "Entregado" significa que el reloj recibió y guardó el mensaje. "Leído" (`messages.read_at`), que alguien presionó el
  encoder al verlo; solo lo escribe el reloj, por `ack`.
- Lo que se hace en el reloj vale de inmediato y se sube después (`sendPending`). Mientras, vive en NVS (`nuevas` y
  `cambios`) y `sync` no lo pisa. Las alarmas creadas ahí quedan a nombre de `duena`, privadas.
- Las respuestas son `device_settings.replies`; `messages.reply` guarda el texto elegido, no una referencia. En el reloj se
  guardan en UTF-8 (`extras.cpp`, `messages.cpp`), porque vuelven al servidor; el resto de los textos, en códigos del LCD.
- Las cuentas regresivas son de los dos: cualquiera las edita o borra. Máximo 3 vigentes, y pasada la fecha se ocultan solas.
  Ese día suenan una vez a `alert_time` (null: no suenan), aunque sea de noche o el reloj esté en silencio.
- Si el firmware empieza a usar un campo nuevo de `sync`, sube `DATA_VERSION` en `alarm.cpp`: si no, no lo pide hasta el
  próximo cambio.
- Solo la web interpreta RTTTL (`lib/melody.ts`); al reloj llegan pares `hz,ms`. Máximo 10 melodías, 150 notas y 30 s. Sin
  melodía elegida (null), o si la borraron, suena la original de `sound.cpp`. En el reloj viven en LittleFS (`melodies.cpp`),
  porque la NVS tiene solo 20 KB; las alarmas guardan una clave de 32 bits (`melodyKey`), no el UUID.
- El encoder usa GPIO 26 para DT, no 33. Su lógica pura está en `knob.h` y `lists.h`.
- Los datos para el reloj se envían solo si cambió `devices.sync_version`. El firmware instalado puede ser más antiguo que
  el servidor: mantén compatibles las respuestas de `pull`.
- `secondsToNext` devuelve 0 para una alarma que toca ahora y aún no suena. Si no, `nube` empieza una espera larga justo en
  ese instante y la web se entera de la alarma cuando ya terminó.
- La tarea `nube` corre en el **núcleo 1**: el TLS ocupa la CPU 7 a 9 s y en el núcleo 0 dispara el watchdog.
- El firmware guarda structs en NVS (`settings.cpp`, `messages.cpp`): si cambias uno, cambia la clave o migra el tamaño.
- Uso estimado: unas 130 mil invocaciones al mes por reloj (espera de 20 s), de 500 mil del plan gratuito.

## Comandos

```sh
pnpm typecheck && pnpm lint && pnpm test:unit && pnpm build
pnpm test:db && pnpm test:api      # requieren `supabase start`
pnpm test:functions                # además requiere `supabase functions serve`
cd firmware && pio test -e native  # lógica pura
cd firmware && pio run -e cucu -t upload
```

- Las suites se pueden ejecutar en paralelo. Los comandos de Supabase contra el proyecto real, uno a la vez.
- `pnpm dev` usa `.env.local` (Supabase local). `pnpm build` y `pnpm start` usan `.env.production.local` (el **real**).
- Abre `http://127.0.0.1:3000`; `localhost` puede dar error 431 por cookies de otros proyectos.
- Si la carga falla con `termios.error: (22, 'Invalid argument')`, desenchufa y vuelve a enchufar el USB.

## Desplegar

1. `supabase db push --dry-run` y luego `supabase db push`. Nunca con el seed: es solo local.
2. `supabase functions deploy pull ack alarm settings --use-api`.
3. Firmware, si cambió, después del servidor.
4. Web: push a `main`; Vercel publica en <https://cucu.martojs.cl>. Comprueba ahí que el cambio llegó.

Con Vercel, la CLI no respeta `.gitignore`; por eso existe `.vercelignore`. Sus rutas llevan `/` inicial para no excluir
`lib/supabase`.

## Secretos

Fuera del repo: `.env.local`, `.env.production.local` y `firmware/src/secrets.h` (host y token del reloj). La clave
secreta de Supabase solo vive en las Edge Functions. No los muestres ni los copies a otros archivos.

## Trabajo con el usuario

- Escribe en español, en la interfaz y en las respuestas.
- Pide confirmación antes de hacer commit o push. El usuario prueba cada cambio en la placa.
- Hay cuentas y un reloj reales: prueba en el Supabase local y no envíes mensajes ni hagas sonar el reloj sin avisar.
