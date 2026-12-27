-- Melodías de los dos, elegibles por alarma y para los mensajes. Sin elegir (null) suena la original del reloj.

create function private.valid_notes(notes smallint[]) returns boolean
language sql immutable set search_path = ''
as $$
  select coalesce(cardinality(notes) between 2 and 300 and cardinality(notes) % 2 = 0 and (
    select bool_and(case when i % 2 = 1 then n = 0 or n between 100 and 5000 else n between 10 and 15000 end)
       and sum(n) filter (where i % 2 = 0) <= 30000
    from unnest(notes) with ordinality as u (n, i)), false)
$$;
revoke all on function private.valid_notes(smallint[]) from public, anon;
grant execute on function private.valid_notes(smallint[]) to authenticated, service_role;

create table public.melodies (
  id uuid primary key default gen_random_uuid(),
  device_id text not null references public.devices (id) on delete cascade,
  name text not null check (char_length(btrim(name)) > 0 and char_length(name) <= 18 and name !~ '[\n\r]'),
  rtttl text not null check (char_length(rtttl) between 1 and 2000),
  notes smallint[] not null check (private.valid_notes(notes)),
  created_at timestamptz not null default now()
);
comment on table public.melodies is 'De los dos: cualquiera las crea, edita y borra.';
comment on column public.melodies.notes is 'Lo que toca el reloj: pares hz, ms. 0 Hz es silencio. Lo calcula la web desde rtttl.';
create index melodies_device_idx on public.melodies (device_id);

alter table public.reminders add column melody_id uuid references public.melodies (id) on delete set null;
create index reminders_melody_idx on public.reminders (melody_id);
alter table public.device_settings add column message_melody uuid references public.melodies (id) on delete set null;
grant insert (melody_id), update (melody_id) on public.reminders to authenticated;
grant update (message_melody) on public.device_settings to authenticated;

create function private.limit_melodies() returns trigger
language plpgsql security definer set search_path = ''
as $$
begin
  perform 1 from public.devices where id = new.device_id for update;
  if (select count(*) from public.melodies m where m.device_id = new.device_id) >= 10 then
    raise exception 'Hay un máximo de 10 melodías' using errcode = '23514';
  end if;
  return new;
end $$;
revoke all on function private.limit_melodies() from public, anon, authenticated;

create trigger melodies_limit before insert on public.melodies
  for each row execute function private.limit_melodies();
create trigger melodies_bump after insert or update or delete on public.melodies
  for each row execute function private.bump_sync_version();

revoke all on public.melodies from public, anon, authenticated;
grant select, delete on public.melodies to authenticated;
grant insert (device_id, name, rtttl, notes), update (name, rtttl, notes) on public.melodies to authenticated;
grant all on public.melodies to service_role;

alter table public.melodies enable row level security;
create policy "ver melodias" on public.melodies for select to authenticated
  using ((select private.current_role()) is not null);
create policy "crear melodias" on public.melodies for insert to authenticated
  with check ((select private.current_role()) is not null);
create policy "editar melodias" on public.melodies for update to authenticated
  using ((select private.current_role()) is not null)
  with check ((select private.current_role()) is not null);
create policy "borrar melodias" on public.melodies for delete to authenticated
  using ((select private.current_role()) is not null);

-- Para empezar: canciones de dominio público.
insert into public.melodies (device_id, name, rtttl, notes)
select d.id, m.name, m.rtttl, m.notes::smallint[]
from public.devices d cross join (values
  ('Cumpleaños feliz', 'Cumpleaños feliz:d=4,o=6,b=140:8c.,16c,d,c,f,2e,8c.,16c,d,c,g,2f,8c.,16c,c7,a,f,e,d,8a#.,16a#,a,f,g,2f',
   '{1047,321,1047,107,1175,429,1047,429,1397,429,1319,857,1047,321,1047,107,1175,429,1047,429,1568,429,1397,857,1047,321,1047,107,2093,429,1760,429,1397,429,1319,429,1175,429,1865,321,1865,107,1760,429,1397,429,1568,429,1397,857}'),
  ('Oda a la alegría', 'Oda a la alegría:d=4,o=6,b=160:e,e,f,g,g,f,e,d,c,c,d,e,e.,8d,2d,e,e,f,g,g,f,e,d,c,c,d,e,d.,8c,2c',
   '{1319,375,1319,375,1397,375,1568,375,1568,375,1397,375,1319,375,1175,375,1047,375,1047,375,1175,375,1319,375,1319,563,1175,188,1175,750,1319,375,1319,375,1397,375,1568,375,1568,375,1397,375,1319,375,1175,375,1047,375,1047,375,1175,375,1319,375,1175,563,1047,188,1047,750}'),
  ('Estrellita', 'Estrellita:d=4,o=6,b=140:c,c,g,g,a,a,2g,f,f,e,e,d,d,2c',
   '{1047,429,1047,429,1568,429,1568,429,1760,429,1760,429,1568,857,1397,429,1397,429,1319,429,1319,429,1175,429,1175,429,1047,857}'),
  ('Para Elisa', 'Para Elisa:d=8,o=6,b=125:e,d#,e,d#,e,b5,d,c,4a5,p,c5,e5,a5,4b5,p,e5,g#5,b5,4c,p,e5,e,d#,e,d#,e,b5,d,c,4a5,p,c5,e5,a5,4b5,p,e5,c,b5,2a5',
   '{1319,240,1245,240,1319,240,1245,240,1319,240,988,240,1175,240,1047,240,880,480,0,240,523,240,659,240,880,240,988,480,0,240,659,240,831,240,988,240,1047,480,0,240,659,240,1319,240,1245,240,1319,240,1245,240,1319,240,988,240,1175,240,1047,240,880,480,0,240,523,240,659,240,880,240,988,480,0,240,659,240,1047,240,988,240,880,960}'),
  ('Minueto en sol', 'Minueto en sol:d=8,o=6,b=130:4d,g5,a5,b5,c,4d,4g5,4g5,4e,c,d,e,f#,4g,4g5,4g5,4c,d,c,b5,a5,4b5,c,b5,a5,g5,4f#5,g5,a5,b5,g5,2a5',
   '{1175,462,784,231,880,231,988,231,1047,231,1175,462,784,462,784,462,1319,462,1047,231,1175,231,1319,231,1480,231,1568,462,784,462,784,462,1047,462,1175,231,1047,231,988,231,880,231,988,462,1047,231,988,231,880,231,784,231,740,462,784,231,880,231,988,231,784,231,880,923}')
) as m (name, rtttl, notes);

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
          'replies', s.replies, 'message_melody', s.message_melody)
        from public.device_settings s where s.device_id = d.id),
      'melodies', (
        select coalesce(jsonb_agg(jsonb_build_object('id', m.id, 'name', m.name, 'notes', array_to_string(m.notes, ','))
          order by m.created_at, m.name), '[]'::jsonb)
        from public.melodies m where m.device_id = d.id),
      'countdowns', (
        select coalesce(jsonb_agg(jsonb_build_object('name', c.name, 'date', c.target_date,
          'time', to_char(c.alert_time, 'HH24:MI'))
          order by c.target_date, c.created_at), '[]'::jsonb)
        from public.countdowns c
        where c.device_id = d.id and c.target_date >= (now() at time zone 'America/Santiago')::date),
      'reminders', (
        select coalesce(jsonb_agg(jsonb_build_object(
          'id', r.id, 'paused', case when r.paused then true end, 'text', r.text, 'date', r.local_date, 'time', to_char(r.local_time, 'HH24:MI'),
          'repeat', r.repeat, 'weekdays', r.weekdays,
          'melody', r.melody_id,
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
