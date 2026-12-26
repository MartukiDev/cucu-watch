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
pnpm test:db     # permisos y RLS dentro de Postgres
pnpm test:api    # privacidad por HTTP con sesiones reales
pnpm typecheck && pnpm lint && pnpm build
```

## Proyecto real de Supabase

1. Crea un proyecto nuevo y enlázalo: `supabase link --project-ref TU_REF`.
2. Aplica el esquema: `supabase db push`. No uses `--include-seed`: el seed es solo local.
3. En Authentication, desactiva el registro de usuarios nuevos y deja activo el ingreso con correo.
4. En Authentication > Users, crea las dos cuentas con el correo confirmado.
5. Genera el token del dispositivo con `node scripts/hash_token.mjs` y guarda el token en un lugar seguro.
6. Completa `supabase/setup.example.sql` en el SQL Editor y ejecútalo.
