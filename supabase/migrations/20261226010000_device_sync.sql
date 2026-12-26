-- Todo lo que el dispositivo necesita saber, en una sola consulta por revisión.
-- Solo la usan las Edge Functions.
create function public.device_poll(p_device text, p_version bigint, p_messages boolean)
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

revoke all on function public.device_poll(text, bigint, boolean) from public, anon, authenticated;
grant execute on function public.device_poll(text, bigint, boolean) to service_role;
