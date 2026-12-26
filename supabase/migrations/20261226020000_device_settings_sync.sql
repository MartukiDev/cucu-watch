-- La configuración viaja junto a los recordatorios, y la pantalla se puede
-- encender durante la noche sin desactivar el apagado automático.

alter table public.device_settings add column display_on_at timestamptz;
comment on column public.device_settings.display_on is 'false: apagada a mano, hasta que alguien la encienda.';
comment on column public.device_settings.display_on_at is
  'Última vez que alguien la encendió. Si fue durante la noche en curso, esa noche no se apaga.';

create function public.set_display(p_on boolean) returns void
language plpgsql security definer set search_path = ''
as $$
begin
  if private.current_role() is null then
    raise exception 'Sin permiso' using errcode = '42501';
  end if;
  update public.device_settings
  set display_on = p_on, display_on_at = case when p_on then now() end
  where device_id is not null;
end $$;
revoke all on function public.set_display(boolean) from public, anon;
grant execute on function public.set_display(boolean) to authenticated;

create or replace function public.device_poll(p_device text, p_version bigint, p_messages boolean)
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
          'display_on_at', floor(extract(epoch from s.display_on_at))::bigint)
        from public.device_settings s where s.device_id = d.id),
      'reminders', (
        select coalesce(jsonb_agg(jsonb_build_object(
          'id', r.id, 'text', r.text, 'date', r.local_date, 'time', to_char(r.local_time, 'HH24:MI'),
          'repeat', r.repeat, 'weekdays', r.weekdays,
          'since', floor(extract(epoch from r.updated_at))::bigint) order by r.created_at), '[]'::jsonb)
        from public.reminders r
        where r.device_id = d.id and not r.paused
          and (r.repeat <> 'una_vez'
               or r.local_date >= (now() at time zone 'America/Santiago')::date - 1))) end,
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
