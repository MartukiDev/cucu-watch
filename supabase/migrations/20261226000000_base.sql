-- Cucú: esquema base, roles y RLS.
-- La web entra como `authenticated`; las Edge Functions, como `service_role`.

create schema if not exists private;
revoke all on schema private from public;
grant usage on schema private to authenticated, service_role;

create type public.user_role as enum ('emisor', 'duena');
create type public.message_status as enum ('pendiente', 'entregado');
create type public.repeat_rule as enum ('una_vez', 'diaria', 'semanal', 'anual');

-- ============ Tablas ============

create table public.profiles (
  id uuid primary key references auth.users (id) on delete cascade,
  role public.user_role not null unique, -- unique: a lo más una cuenta por rol
  name text not null check (char_length(btrim(name)) between 1 and 40)
);

create table public.devices (
  id text primary key,
  name text not null default 'Cucú',
  token_hash text not null check (token_hash ~ '^[0-9a-f]{64}$'),
  sync_version bigint not null default 1,
  last_seen timestamptz,
  created_at timestamptz not null default now()
);
comment on column public.devices.token_hash is 'SHA-256 del token. La web no tiene permiso para leerlo.';
comment on column public.devices.sync_version is 'Sube con cada cambio de recordatorios o configuración.';

create table public.device_settings (
  device_id text primary key references public.devices (id) on delete cascade,
  city_name text not null default 'Putaendo, Región de Valparaíso, Chile'
    check (char_length(btrim(city_name)) between 1 and 120),
  latitude double precision not null default -32.62642 check (latitude between -90 and 90),
  longitude double precision not null default -70.7184 check (longitude between -180 and 180),
  night_start time(0) not null default '23:00',
  night_end time(0) not null default '08:00',
  night_display_off boolean not null default false,
  display_on boolean not null default true,
  updated_at timestamptz not null default now()
);

create table public.messages (
  id uuid primary key default gen_random_uuid(),
  seq bigint generated always as identity unique, -- orden de entrega sin empates
  device_id text not null references public.devices (id) on delete cascade,
  author_id uuid not null default auth.uid() references public.profiles (id) on delete cascade,
  text text not null check (char_length(btrim(text)) > 0 and char_length(text) <= 280),
  status public.message_status not null default 'pendiente',
  created_at timestamptz not null default now(),
  delivered_at timestamptz,
  check ((status = 'entregado') = (delivered_at is not null))
);
create index messages_pending_idx on public.messages (device_id, seq) where status = 'pendiente';

create table public.reminders (
  id uuid primary key default gen_random_uuid(),
  device_id text not null references public.devices (id) on delete cascade,
  created_by uuid not null default auth.uid() references public.profiles (id) on delete cascade,
  text text check (char_length(text) <= 60),
  -- Fecha y hora de pared en America/Santiago, no un instante UTC.
  local_date date not null,
  local_time time(0) not null check (extract(second from local_time) = 0),
  repeat public.repeat_rule not null default 'una_vez',
  weekdays smallint, -- máscara de bits: lunes = 1, martes = 2, ... domingo = 64
  paused boolean not null default false,
  shared boolean not null default false,
  created_at timestamptz not null default now(),
  updated_at timestamptz not null default now(),
  constraint weekdays_only_if_weekly check (
    case when repeat = 'semanal'
      then weekdays is not null and weekdays between 1 and 127
      else weekdays is null end
  )
);
create index reminders_device_idx on public.reminders (device_id);
create index reminders_created_by_idx on public.reminders (created_by);

create table public.alarm_events (
  id uuid primary key default gen_random_uuid(),
  device_id text not null references public.devices (id) on delete cascade,
  reminder_id uuid references public.reminders (id) on delete set null,
  occurrence timestamp(0) not null, -- hora local programada
  started_at timestamptz not null default now(),
  ended_at timestamptz,
  stop_requested_at timestamptz,
  unique (reminder_id, occurrence) -- un reintento del dispositivo no duplica la alarma
);
comment on table public.alarm_events is
  'Sin texto a propósito. reminder_id y occurrence no son legibles desde la web.';
create index alarm_events_open_idx on public.alarm_events (device_id, started_at desc) where ended_at is null;

-- ============ Funciones auxiliares ============

create function private.current_role() returns public.user_role
language sql stable security definer set search_path = ''
as $$ select role from public.profiles where id = auth.uid() $$;

create function private.can_see_reminder(created_by uuid, shared boolean) returns boolean
language sql stable set search_path = ''
as $$
  select coalesce(
    created_by = auth.uid()
    or private.current_role() = 'duena'
    or (private.current_role() = 'emisor' and shared), false)
$$;

create function private.touch_updated_at() returns trigger
language plpgsql set search_path = ''
as $$ begin new.updated_at := now(); return new; end $$;

create function private.create_device_settings() returns trigger
language plpgsql security definer set search_path = ''
as $$
begin
  insert into public.device_settings (device_id) values (new.id);
  return new;
end $$;

create function private.bump_sync_version() returns trigger
language plpgsql security definer set search_path = ''
as $$
begin
  update public.devices set sync_version = sync_version + 1
  where id = case when tg_op = 'DELETE' then old.device_id else new.device_id end;
  return null;
end $$;

-- Quien edita un recordatorio ajeno no puede cambiar su privacidad.
create function private.guard_reminder_owner() returns trigger
language plpgsql set search_path = ''
as $$
begin
  if auth.uid() is not null and old.created_by <> auth.uid()
     and new.shared is distinct from old.shared then
    raise exception 'Solo quien creó el recordatorio puede cambiar "Compartir"'
      using errcode = '42501';
  end if;
  return new;
end $$;

-- El dispositivo guarda hasta 50 recordatorios activos.
create function private.limit_active_reminders() returns trigger
language plpgsql security definer set search_path = ''
as $$
declare
  today date := (now() at time zone 'America/Santiago')::date;
begin
  if new.paused or (new.repeat = 'una_vez' and new.local_date < today) then
    return new;
  end if;
  perform 1 from public.devices where id = new.device_id for update;
  if (select count(*) from public.reminders r
      where r.device_id = new.device_id and r.id <> new.id and not r.paused
        and (r.repeat <> 'una_vez' or r.local_date >= today)) >= 50 then
    raise exception 'Hay un máximo de 50 recordatorios activos' using errcode = '23514';
  end if;
  return new;
end $$;

create trigger devices_create_settings after insert on public.devices
  for each row execute function private.create_device_settings();
create trigger settings_touch before update on public.device_settings
  for each row execute function private.touch_updated_at();
create trigger settings_bump after update on public.device_settings
  for each row execute function private.bump_sync_version();
create trigger reminders_guard before update on public.reminders
  for each row execute function private.guard_reminder_owner();
create trigger reminders_limit before insert or update on public.reminders
  for each row execute function private.limit_active_reminders();
create trigger reminders_touch before update on public.reminders
  for each row execute function private.touch_updated_at();
create trigger reminders_bump after insert or update or delete on public.reminders
  for each row execute function private.bump_sync_version();

-- ============ Alarma sonando ============

-- Una alarma sin cierre (por ejemplo, por un corte de luz) deja de contar a los 60 s.
create function public.current_alarm()
returns table (id uuid, started_at timestamptz, text_visible boolean, text text, stop_requested boolean)
language sql stable security definer set search_path = ''
as $$
  select e.id, e.started_at, v.ok, case when v.ok then r.text end, e.stop_requested_at is not null
  from public.alarm_events e
  left join public.reminders r on r.id = e.reminder_id
  cross join lateral (
    select r.id is not null and private.can_see_reminder(r.created_by, r.shared) as ok
  ) v
  where private.current_role() is not null
    and e.ended_at is null
    and e.started_at > now() - interval '60 seconds'
  order by e.started_at desc
  limit 1
$$;

create function public.stop_alarm(alarm_id uuid) returns boolean
language plpgsql security definer set search_path = ''
as $$
begin
  if private.current_role() is null then
    raise exception 'Sin permiso' using errcode = '42501';
  end if;
  update public.alarm_events e
  set stop_requested_at = coalesce(e.stop_requested_at, now())
  where e.id = alarm_id and e.ended_at is null;
  return found;
end $$;

-- ============ Permisos por columna ============

revoke all on all tables in schema public from public, anon, authenticated;
revoke all on all functions in schema public from public, anon, authenticated;
revoke all on all functions in schema private from public, anon, authenticated;

grant select on public.profiles to authenticated;
grant select (id, name, last_seen) on public.devices to authenticated;
grant select on public.device_settings to authenticated;
grant update (city_name, latitude, longitude, night_start, night_end, night_display_off, display_on)
  on public.device_settings to authenticated;
grant select on public.messages to authenticated;
grant insert (device_id, text) on public.messages to authenticated;
grant select, delete on public.reminders to authenticated;
grant insert (device_id, text, local_date, local_time, repeat, weekdays, paused, shared)
  on public.reminders to authenticated;
grant update (text, local_date, local_time, repeat, weekdays, paused, shared)
  on public.reminders to authenticated;
grant select (id, device_id, started_at, ended_at, stop_requested_at)
  on public.alarm_events to authenticated;

grant execute on function private.current_role(), private.can_see_reminder(uuid, boolean) to authenticated;
grant execute on function public.current_alarm(), public.stop_alarm(uuid) to authenticated;

grant all on all tables in schema public to service_role;
grant all on all sequences in schema public to service_role;
grant execute on all functions in schema private to service_role;

-- ============ RLS ============

alter table public.profiles enable row level security;
alter table public.devices enable row level security;
alter table public.device_settings enable row level security;
alter table public.messages enable row level security;
alter table public.reminders enable row level security;
alter table public.alarm_events enable row level security;

-- `private.current_role() is not null` exige ser una de las dos cuentas con perfil.
create policy "ver perfiles" on public.profiles for select to authenticated
  using ((select private.current_role()) is not null);
create policy "ver dispositivo" on public.devices for select to authenticated
  using ((select private.current_role()) is not null);
create policy "ver configuracion" on public.device_settings for select to authenticated
  using ((select private.current_role()) is not null);
create policy "cambiar configuracion" on public.device_settings for update to authenticated
  using ((select private.current_role()) is not null)
  with check ((select private.current_role()) is not null);

create policy "ver mensajes" on public.messages for select to authenticated
  using ((select private.current_role()) is not null);
create policy "emisor envia mensajes" on public.messages for insert to authenticated
  with check ((select private.current_role()) = 'emisor' and author_id = (select auth.uid()));

create policy "ver recordatorios" on public.reminders for select to authenticated
  using (private.can_see_reminder(created_by, shared));
create policy "crear recordatorios" on public.reminders for insert to authenticated
  with check ((select private.current_role()) is not null and created_by = (select auth.uid()));
create policy "editar recordatorios" on public.reminders for update to authenticated
  using (private.can_see_reminder(created_by, shared))
  with check (private.can_see_reminder(created_by, shared));
create policy "borrar recordatorios" on public.reminders for delete to authenticated
  using (created_by = (select auth.uid()) or (select private.current_role()) = 'duena');

create policy "ver alarmas" on public.alarm_events for select to authenticated
  using ((select private.current_role()) is not null);
