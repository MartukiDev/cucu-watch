-- Respuestas cortas que se eligen en el reloj al leer un mensaje, y cuentas regresivas.

-- ============ Respuestas ============

create function private.valid_replies(replies text[]) returns boolean
language sql immutable set search_path = ''
as $$
  select cardinality(replies) <= 8 and coalesce((
    select bool_and(r is not null and char_length(btrim(r)) > 0 and char_length(r) <= 18 and r !~ '[\n\r]')
    from unnest(replies) r), true)
$$;
revoke all on function private.valid_replies(text[]) from public, anon;
grant execute on function private.valid_replies(text[]) to authenticated, service_role;

alter table public.device_settings add column replies text[] not null
  default array['Te amo ♥', 'Yo también ♥', '¡Gracias!', 'Jajaja', 'Ya voy', 'Te llamo después']
  constraint replies_fit_the_lcd check (private.valid_replies(replies));
comment on column public.device_settings.replies is 'Hasta 8, de 18 letras: una fila del menú del reloj.';
grant update (replies) on public.device_settings to authenticated;

-- Se guarda el texto elegido: editar la lista después no cambia lo que ya se respondió.
alter table public.messages
  add column reply text check (char_length(btrim(reply)) > 0 and char_length(reply) <= 18),
  add constraint reply_only_if_read check (reply is null or read_at is not null);
comment on column public.messages.reply is 'Respuesta elegida en el reloj. Solo la escribe el reloj, una vez.';

-- ============ Cuentas regresivas ============

create table public.countdowns (
  id uuid primary key default gen_random_uuid(),
  device_id text not null references public.devices (id) on delete cascade,
  created_by uuid not null default auth.uid() references public.profiles (id) on delete cascade,
  name text not null check (char_length(btrim(name)) > 0 and char_length(name) <= 20 and name !~ '[\n\r]'),
  target_date date not null, -- fecha en Chile
  created_at timestamptz not null default now()
);
comment on table public.countdowns is 'De los dos: cualquiera las ve, edita y borra. Pasada la fecha dejan de mostrarse.';
create index countdowns_device_idx on public.countdowns (device_id);

create function private.limit_countdowns() returns trigger
language plpgsql security definer set search_path = ''
as $$
declare
  today date := (now() at time zone 'America/Santiago')::date;
begin
  if new.target_date < today then return new; end if;
  perform 1 from public.devices where id = new.device_id for update;
  if (select count(*) from public.countdowns c
      where c.device_id = new.device_id and c.id <> new.id and c.target_date >= today) >= 3 then
    raise exception 'Hay un máximo de 3 cuentas regresivas' using errcode = '23514';
  end if;
  return new;
end $$;
revoke all on function private.limit_countdowns() from public, anon, authenticated;

create trigger countdowns_limit before insert or update on public.countdowns
  for each row execute function private.limit_countdowns();
create trigger countdowns_bump after insert or update or delete on public.countdowns
  for each row execute function private.bump_sync_version();

revoke all on public.countdowns from public, anon, authenticated;
grant select, delete on public.countdowns to authenticated;
grant insert (device_id, name, target_date), update (name, target_date) on public.countdowns to authenticated;
grant all on public.countdowns to service_role;

alter table public.countdowns enable row level security;
create policy "ver cuentas" on public.countdowns for select to authenticated
  using ((select private.current_role()) is not null);
create policy "crear cuentas" on public.countdowns for insert to authenticated
  with check ((select private.current_role()) is not null and created_by = (select auth.uid()));
create policy "editar cuentas" on public.countdowns for update to authenticated
  using ((select private.current_role()) is not null)
  with check ((select private.current_role()) is not null);
create policy "borrar cuentas" on public.countdowns for delete to authenticated
  using ((select private.current_role()) is not null);

-- ============ Sincronización ============

create or replace function public.device_poll(
  p_device text, p_version bigint, p_messages boolean, p_paused boolean default false)
returns jsonb
language sql stable set search_path = ''
as $$
  select jsonb_strip_nulls(jsonb_build_object(
    'message', case when p_messages then (
      select jsonb_build_object('id', m.id, 'text', m.text)
      from public.messages m
      where m.device_id = d.id and m.status = 'pendiente'
      order by m.seq limit 1) end,
    -- Sin versión (firmware antiguo) no se envía la sincronización.
    'sync', case when d.sync_version <> p_version then jsonb_build_object(
      'version', d.sync_version,
      'settings', (
        select jsonb_build_object(
          'city', s.city_name, 'latitude', s.latitude, 'longitude', s.longitude,
          'night_start', to_char(s.night_start, 'HH24:MI'), 'night_end', to_char(s.night_end, 'HH24:MI'),
          'night_display_off', s.night_display_off, 'display_on', s.display_on,
          'display_on_at', floor(extract(epoch from s.display_on_at))::bigint,
          'replies', s.replies)
        from public.device_settings s where s.device_id = d.id),
      'countdowns', (
        select coalesce(jsonb_agg(jsonb_build_object('name', c.name, 'date', c.target_date)
          order by c.target_date, c.created_at), '[]'::jsonb)
        from public.countdowns c
        where c.device_id = d.id and c.target_date >= (now() at time zone 'America/Santiago')::date),
      'reminders', (
        select coalesce(jsonb_agg(jsonb_build_object(
          'id', r.id, 'paused', case when r.paused then true end, 'text', r.text, 'date', r.local_date, 'time', to_char(r.local_time, 'HH24:MI'),
          'repeat', r.repeat, 'weekdays', r.weekdays,
          'since', floor(extract(epoch from r.updated_at))::bigint) order by r.created_at), '[]'::jsonb)
        from (
          select * from public.reminders x
          where x.device_id = d.id and (p_paused or not x.paused)
            and (x.repeat <> 'una_vez'
                 or x.local_date >= (now() at time zone 'America/Santiago')::date - 1)
          -- El reloj guarda 50: si no caben, sobran las pausadas.
          order by x.paused, x.created_at limit case when p_paused then 50 end) r)) end,
    'stop', a.id,
    'ringing', a.open))
  from public.devices d
  left join lateral (
    select true as open, case when e.stop_requested_at is not null then e.id end as id
    from public.alarm_events e
    where e.device_id = d.id and e.ended_at is null and e.started_at > now() - interval '60 seconds'
    order by e.started_at desc limit 1) a on true
  where d.id = p_device
$$;
