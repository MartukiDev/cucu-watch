# Cucú

Reloj de mesa con ESP32 que muestra hora, clima, recordatorios y mensajes enviados desde una web.

## Desarrollo local

Requiere Node 24, pnpm, Docker y Supabase CLI.

```sh
pnpm install
supabase start
cp .env.example .env.local   # con la URL y la clave "publishable" de `supabase status`
pnpm dev
```

Abre <http://127.0.0.1:3000>. Con `localhost`, las cookies de otros proyectos pueden causar un error 431.

Cuentas locales: `emisor@cucu.local` y `duena@cucu.local`, clave `cucu-local-123`.

`supabase db reset` borra la base local y la vuelve a crear con esos datos.

## Pruebas

```sh
pnpm test:unit        # división de texto y caracteres del LCD
pnpm test:db          # permisos y RLS dentro de Postgres
pnpm test:api         # privacidad por HTTP con sesiones reales
pnpm test:functions   # pull y ack; antes, en otra terminal: supabase functions serve
pnpm typecheck && pnpm lint && pnpm build
```

`shared/lcd-cases.json` contiene los casos que deben cumplir por igual la web y el firmware.

## Proyecto real de Supabase

1. Crea un proyecto nuevo y enlázalo: `supabase link --project-ref TU_REF`.
2. Aplica el esquema: `supabase db push`. No uses `--include-seed`: el seed es solo local.
3. En Authentication, desactiva el registro de usuarios nuevos y deja activo el ingreso con correo.
4. En Authentication > Users, crea las dos cuentas con el correo confirmado.
5. Genera el token del dispositivo con `node scripts/hash_token.mjs` y guarda el token en un lugar seguro.
6. Completa `supabase/setup.example.sql` en el SQL Editor y ejecútalo.
7. Publica las funciones del reloj: `supabase functions deploy pull ack alarm`.
8. Copia `firmware/src/secrets.example.h` como `firmware/src/secrets.h` y complétalo con el host y el token.

## Cómo se comporta

- **Alarmas y recordatorios** son lo mismo en la base de datos y en el reloj. La web los separa: una alarma no tiene texto y un recordatorio sí.
- Suenan 30 segundos, también de noche y sin internet. Si el reloj se reinicia sin internet no sabe la hora (no tiene RTC) y no suenan hasta que vuelva la conexión.
- **De noche** los mensajes no suenan. Si además la pantalla está apagada, esperan y se muestran sin sonido al terminar el horario.
- **Encender la pantalla** durante la noche vale hasta que esa noche termina. Apagarla a mano vale hasta que alguien la encienda.

## Firmware

Requiere [PlatformIO](https://platformio.org). Los comandos se ejecutan dentro de `firmware/`.

```sh
pio test -e native                  # lógica pura, sin placa
pio run -e cucu                     # compilar
pio run -e cucu -t upload           # cargar en la placa
pio device monitor                  # ver el registro
```

| Conexión | GPIO |
|---|---|
| LCD SDA / SCL | 21 / 22 |
| Buzzer pasivo | 25 |
| Encoder A / B / pulsador (reservados) | 32 / 33 / 27 |

El LCD se alimenta con 5 V. Su dirección (0x27 o 0x3F) se detecta sola.

**WiFi:** sin una red guardada, el reloj crea la red `Cucu-Setup`. Si la red guardada no aparece en 3 minutos
(15 si ya estaba conectado), abre ese portal por 3 minutos y luego vuelve a intentar con la red guardada.

**Botón BOOT:** una pulsación corta muestra el estado y los caracteres especiales. Mantenerlo 5 segundos borra el WiFi.

Una `x` arriba a la derecha indica que no hay WiFi.
