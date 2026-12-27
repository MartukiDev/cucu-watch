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
pnpm test:unit        # texto del LCD, repeticiones y horario nocturno
pnpm test:db          # permisos y RLS dentro de Postgres
pnpm test:api         # privacidad por HTTP con sesiones reales
pnpm test:functions   # pull, ack y alarm; antes, en otra terminal: supabase functions serve
pnpm typecheck && pnpm lint && pnpm build
```

`shared/` contiene los casos que deben cumplir por igual la web y el firmware.

## Proyecto real de Supabase

1. Crea un proyecto nuevo y enlázalo: `supabase link --project-ref TU_REF`.
2. Aplica el esquema: `supabase db push`. No uses `--include-seed`: el seed es solo local.
3. En Authentication, desactiva el registro de usuarios nuevos y deja activo el ingreso con correo.
4. En Authentication > Users, crea las dos cuentas con el correo confirmado.
5. Genera el token del dispositivo con `node scripts/hash_token.mjs` y guarda el token en un lugar seguro.
6. Completa `supabase/setup.example.sql` en el SQL Editor y ejecútalo.
7. Publica las funciones del reloj: `supabase functions deploy pull ack alarm`.
8. Copia `firmware/src/secrets.example.h` como `firmware/src/secrets.h` y complétalo con el host y el token.

## Publicar la web en Vercel

1. En <https://vercel.com/new>, importa el repositorio de GitHub. No cambies la carpeta ni los comandos.
2. En Environment Variables agrega `NEXT_PUBLIC_SUPABASE_URL` y `NEXT_PUBLIC_SUPABASE_PUBLISHABLE_KEY`,
   las mismas de `.env.example`. No agregues la service role key ni el token del reloj.
3. Presiona Deploy. Desde ahí, cada push a `main` publica la nueva versión.

La región (`vercel.json`) es Montreal, la misma del proyecto de Supabase. Si creas el tuyo en otra, cámbiala.
El reloj no depende de Vercel: habla directo con Supabase.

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

### Conexiones

| Pieza | Pin | ESP32 |
|---|---|---|
| LCD 20x4 con módulo I2C | VCC | 5V (VIN) |
| | GND | GND |
| | SDA | GPIO 21 |
| | SCL | GPIO 22 |
| Buzzer pasivo | + | GPIO 25 |
| | − | GND |
| Encoder | CLK / DT / SW | GPIO 32 / 26 / 27 |
| | + | 3V3 (nunca 5V) |
| | GND | GND |

El LCD se alimenta con 5 V. Su dirección (0x27 o 0x3F) se detecta sola.

### Uso del encoder

Sin tocarlo, el reloj repite: hora y fecha, clima, último mensaje y cuentas regresivas.

| Gesto | En la pantalla principal | En el menú |
|---|---|---|
| Girar | Pasa a la pantalla siguiente o anterior | Se mueve por la lista o cambia el valor |
| 1 clic | Abre el menú. En un mensaje nuevo, lo marca como leído y ofrece responder | Entra, cambia o guarda |
| 3 clics | Apaga o enciende la pantalla | |
| Mantener presionado | Quita o devuelve el sonido de los mensajes | Vuelve atrás sin guardar |

Las melodías se componen o pegan en la web (Configuración, Melodías), en formato RTTTL. Caben 10, de hasta 30 segundos.

El día de una cuenta regresiva suena una melodía a la hora elegida en la web; cualquier toque la quita.

Con una alarma sonando, un clic la apaga y otro quita el texto; girar la pospone 5 minutos. Con la pantalla apagada, un toque la enciende 15 segundos.

- **Reloj:** crea una alarma (una vez o todos los días) y lista las que hay, con sus recordatorios. Un clic en una
  permite prenderla o apagarla, elegir su melodía (se escucha al girar), cancelar si está pospuesta, y borrarla. Si era de una sola vez y ya pasó, al prenderla queda para la próxima vez que sea esa hora.
- **Mensajes:** los últimos 11, del más nuevo al más antiguo. Un clic marca como leído el que sea nuevo y
  permite responder, una vez por mensaje, con una de las respuestas cargadas en la web (Mensajes, Editar respuestas).
- **Pomodoro:** 4 rondas de trabajo y descanso (25 y 5 minutos, ajustables), con aviso sonoro. Sigue corriendo fuera del
  menú, bajo la hora. Un corte de luz lo termina.
- **Configuración:** pantalla, apagado de noche, horario de noche, sonido y melodía de los mensajes, e información.

El menú se cierra solo a los 45 segundos. Girar rápido avanza los minutos de 5 en 5. Todo funciona sin internet y se sube
al volver la conexión; en la web se ve en menos de un minuto. Las alarmas creadas aquí quedan privadas, de la dueña.

### Instalación en su casa

1. Enchufa el reloj a un cargador USB de 5 V.
2. Con el teléfono, conéctate a la red `Cucu-Setup`. Si no se abre sola la página, entra a <http://192.168.4.1>.
3. Elige la red WiFi (solo 2,4 GHz) y escribe la contraseña.
4. En menos de un minuto debe mostrar la hora. En la web, Inicio debe decir que el reloj está conectado.

Para cambiar de red más adelante, mantén presionado BOOT 5 segundos y repite los pasos.

### Cortes de WiFi y de luz

**WiFi:** sin una red guardada, el reloj crea la red `Cucu-Setup`. Si la red guardada no aparece en 3 minutos
(15 si ya estaba conectado), abre ese portal por 3 minutos y luego vuelve a intentar con la red guardada.

**Botón BOOT:** una pulsación corta muestra el estado y los caracteres especiales. Mantenerlo 5 segundos borra el WiFi.

**Sin internet:** sigue mostrando la hora y sonando las alarmas ya recibidas. El clima desaparece cuando queda viejo.
Los mensajes esperan en Supabase y llegan al volver la conexión.

**Corte de luz:** conserva WiFi, mensajes, alarmas y configuración. Al volver con internet, recupera la hora y suena una
alarma perdida solo si pasaron menos de 5 minutos.

Una `x` arriba a la derecha indica que no hay WiFi.
