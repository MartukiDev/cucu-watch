-- El menú del reloj lista también las alarmas pausadas, para poder prenderlas.
-- p_paused = false: firmware anterior, que las haría sonar.
drop function public.device_poll(text, bigint, boolean);
create function public.device_poll(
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
          'display_on_at', floor(extract(epoch from s.display_on_at))::bigint)
        from public.device_settings s where s.device_id = d.id),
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

revoke all on function public.device_poll(text, bigint, boolean, boolean) from public, anon, authenticated;
grant execute on function public.device_poll(text, bigint, boolean, boolean) to service_role;
