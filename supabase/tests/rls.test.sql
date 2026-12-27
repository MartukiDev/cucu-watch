begin;
create extension if not exists pgtap with schema extensions;
select plan(83);

create function pg_temp.login(uid text) returns void language plpgsql as $$
begin
  perform set_config('request.jwt.claims', json_build_object('sub', uid, 'role', 'authenticated')::text, true);
  perform set_config('role', 'authenticated', true);
end $$;
-- Filas afectadas por un UPDATE o DELETE con el usuario actual.
create function pg_temp.affected(q text) returns bigint language plpgsql as $$
declare n bigint; begin execute q; get diagnostics n = row_count; return n; end $$;

\set emisor '11111111-1111-1111-1111-111111111111'
\set duena '22222222-2222-2222-2222-222222222222'
\set intruso '33333333-3333-3333-3333-333333333333'

-- Parte sin datos previos; el rollback final los restaura.
delete from public.alarm_events;
delete from public.reminders;
delete from public.messages;
delete from public.countdowns;
delete from public.melodies;

insert into public.reminders (id, device_id, created_by, text, local_date, local_time, shared) values
  ('a0000000-0000-0000-0000-000000000001', 'cucu-001', :'duena', 'privado', '2099-01-01', '09:00', false),
  ('a0000000-0000-0000-0000-000000000002', 'cucu-001', :'duena', 'compartido', '2099-01-01', '10:00', true),
  ('a0000000-0000-0000-0000-000000000003', 'cucu-001', :'emisor', 'del emisor', '2099-01-01', '11:00', false);
insert into public.alarm_events (id, device_id, reminder_id, occurrence) values
  ('b0000000-0000-0000-0000-000000000001', 'cucu-001', 'a0000000-0000-0000-0000-000000000001', '2099-01-01 09:00');

-- ---------- Emisor ----------
select pg_temp.login(:'emisor');
select results_eq('select text from public.reminders order by local_time',
  array['compartido', 'del emisor'], 'emisor: ve los suyos y los compartidos, no los privados');
select is_empty($$select 1 from public.reminders where id = 'a0000000-0000-0000-0000-000000000001'$$,
  'emisor: no lee un privado aunque conozca su id');
select is(pg_temp.affected($$update public.reminders set text = 'x' where id = 'a0000000-0000-0000-0000-000000000001'$$),
  0::bigint, 'emisor: no edita un privado');
select is(pg_temp.affected($$update public.reminders set shared = true$$ || $$ where id = 'a0000000-0000-0000-0000-000000000001'$$),
  0::bigint, 'emisor: no puede compartirse un privado');
select is(pg_temp.affected($$delete from public.reminders where id = 'a0000000-0000-0000-0000-000000000001'$$),
  0::bigint, 'emisor: no borra un privado');
select is(pg_temp.affected($$update public.reminders set text = 'editado' where id = 'a0000000-0000-0000-0000-000000000002'$$),
  1::bigint, 'emisor: edita un compartido');
select throws_ok($$update public.reminders set shared = false where id = 'a0000000-0000-0000-0000-000000000002'$$,
  '42501', null, 'emisor: no cambia "Compartir" en uno de ella');
select is(pg_temp.affected($$delete from public.reminders where id = 'a0000000-0000-0000-0000-000000000002'$$),
  0::bigint, 'emisor: no borra uno compartido de ella');
select throws_ok($$update public.reminders set created_by = '11111111-1111-1111-1111-111111111111'$$,
  '42501', null, 'emisor: no cambia la autoría');
select throws_ok($$insert into public.reminders (device_id, created_by, local_date, local_time)
  values ('cucu-001', '22222222-2222-2222-2222-222222222222', '2099-01-01', '09:00')$$,
  '42501', null, 'emisor: no crea a nombre de ella');
select lives_ok($$insert into public.reminders (device_id, local_date, local_time) values ('cucu-001', '2099-01-01', '12:00')$$,
  'emisor: crea una alarma sin texto');
select lives_ok($$insert into public.messages (device_id, text) values ('cucu-001', 'hola')$$, 'emisor: envía mensajes');
select throws_ok($$insert into public.messages (device_id, text, status) values ('cucu-001', 'x', 'entregado')$$,
  '42501', null, 'emisor: no falsea el estado de entrega');
select throws_ok($$insert into public.messages (device_id, text) values ('cucu-001', '   ')$$,
  '23514', null, 'un mensaje vacío se rechaza');
select throws_ok($$insert into public.messages (device_id, text) values ('cucu-001', repeat('a', 281))$$,
  '23514', null, 'un mensaje de más de 280 caracteres se rechaza');
select throws_ok($$update public.messages set read_at = now()$$, '42501', null, 'emisor: no marca mensajes como leídos');
select is((select count(*) from public.messages), 1::bigint, 'emisor: ve el historial');
select results_eq('select text_visible, text from public.current_alarm()',
  $$values (false, null::text)$$, 'emisor: ve que suena una alarma privada, sin el texto');
select throws_ok('select reminder_id from public.alarm_events', '42501', null,
  'emisor: no ve qué recordatorio originó la alarma');
select throws_ok('select token_hash from public.devices', '42501', null, 'emisor: no lee el hash del token');
select throws_ok('select sync_version from public.devices', '42501', null,
  'emisor: no puede deducir cambios privados por la versión');
select is(pg_temp.affected($$update public.device_settings set night_display_off = true$$), 1::bigint,
  'emisor: cambia la configuración');
select throws_ok($$update public.profiles set role = 'duena'$$, '42501', null, 'emisor: no cambia su rol');
select ok(public.stop_alarm('b0000000-0000-0000-0000-000000000001'), 'emisor: apaga una alarma, incluso privada');
select lives_ok($$insert into public.countdowns (device_id, name, target_date) values ('cucu-001', 'Viaje', '2099-01-10')$$,
  'emisor: crea una cuenta regresiva');
select throws_ok($$insert into public.countdowns (device_id, created_by, name, target_date)
  values ('cucu-001', '22222222-2222-2222-2222-222222222222', 'x', '2099-01-10')$$,
  '42501', null, 'emisor: no crea una cuenta a nombre de ella');
select lives_ok($$update public.device_settings set replies = array['Sí ♥', 'No']$$, 'emisor: edita las respuestas');
select throws_ok($$update public.device_settings set replies = array['1234567890123456789']$$, '23514', null,
  'una respuesta de más de 18 letras se rechaza');
select throws_ok($$update public.device_settings set replies = array[' ']$$, '23514', null, 'una respuesta vacía se rechaza');
select throws_ok($$update public.device_settings set replies = array_fill('a'::text, array[9])$$, '23514', null,
  'no hay más de 8 respuestas');
select throws_ok($$update public.messages set reply = 'x'$$, '42501', null, 'emisor: no inventa respuestas');
select lives_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  values ('cucu-001', 'Una', 'x:d=4:a', '{880,500,0,100}')$$, 'emisor: crea una melodía');
select throws_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  values ('cucu-001', 'x', 'x', '{880}')$$, '23514', null, 'una melodía con notas incompletas se rechaza');
select throws_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  values ('cucu-001', 'x', 'x', '{20,500}')$$, '23514', null, 'una nota fuera de rango se rechaza');
select throws_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  values ('cucu-001', 'x', 'x', '{880,15000,880,15000,880,10}')$$, '23514', null, 'una melodía de más de 30 s se rechaza');

-- ---------- Dueña ----------
select pg_temp.login(:'duena');
select is((select count(*) from public.reminders), 4::bigint, 'dueña: ve los suyos y los del emisor');
select is(pg_temp.affected($$update public.reminders set text = 'ok' where id = 'a0000000-0000-0000-0000-000000000003'$$),
  1::bigint, 'dueña: edita los del emisor');
select is(pg_temp.affected($$delete from public.reminders where id = 'a0000000-0000-0000-0000-000000000003'$$),
  1::bigint, 'dueña: borra los del emisor');
select lives_ok($$update public.reminders set shared = true where id = 'a0000000-0000-0000-0000-000000000001'$$,
  'dueña: comparte uno suyo');
select lives_ok($$update public.reminders set shared = false where id = 'a0000000-0000-0000-0000-000000000001'$$,
  'dueña: deja de compartirlo');
select throws_ok($$insert into public.messages (device_id, text) values ('cucu-001', 'x')$$,
  '42501', null, 'dueña: no envía mensajes');
select throws_ok($$update public.messages set read_at = now()$$, '42501', null, 'dueña: solo marca como leído desde el reloj');
select is((select count(*) from public.messages), 1::bigint, 'dueña: ve el historial');
select is(pg_temp.affected($$update public.device_settings set display_on = false$$), 1::bigint,
  'dueña: cambia la configuración');
select lives_ok('select public.set_display(true)', 'dueña: enciende la pantalla');
select ok((select display_on and display_on_at is not null from public.device_settings), 'encender guarda el momento');
select results_eq('select text_visible, text, stop_requested from public.current_alarm()',
  $$values (true, 'privado'::text, true)$$, 'dueña: ve el texto de su alarma');
select ok(public.stop_alarm('b0000000-0000-0000-0000-000000000001'), 'dueña: apaga una alarma');
select throws_ok($$select public.device_poll('cucu-001', 0, true)$$, '42501', null,
  'la web no puede usar la consulta del dispositivo');
select throws_ok($$insert into public.reminders (device_id, local_date, local_time, repeat)
  values ('cucu-001', '2099-01-01', '09:00', 'semanal')$$, '23514', null, 'semanal exige elegir días');
select throws_ok($$insert into public.reminders (device_id, local_date, local_time)
  select 'cucu-001', '2099-01-01', '09:00' from generate_series(1, 51)$$,
  '23514', null, 'no hay más de 50 recordatorios activos');
select is(pg_temp.affected($$update public.countdowns set name = 'Viaje al sur'$$), 1::bigint,
  'dueña: edita una cuenta regresiva del emisor');
select lives_ok($$insert into public.countdowns (device_id, name, target_date)
  values ('cucu-001', 'Navidad', '2099-12-25'), ('cucu-001', 'Pasada', '2020-01-01')$$, 'dueña: crea cuentas regresivas');
select throws_ok($$insert into public.countdowns (device_id, name, target_date)
  values ('cucu-001', 'tres', '2099-01-01'), ('cucu-001', 'cuatro', '2099-01-01')$$, '23514', null,
  'no hay más de 3 cuentas vigentes');
select throws_ok($$insert into public.countdowns (device_id, name, target_date)
  values ('cucu-001', repeat('a', 41), '2099-01-01')$$, '23514', null, 'un nombre de más de 40 letras se rechaza');
select lives_ok($$update public.device_settings set replies = '{}'$$, 'dueña: puede dejar la lista de respuestas vacía');
select throws_ok($$update public.messages set reply = 'x'$$, '42501', null, 'dueña: solo responde desde el reloj');
select is(pg_temp.affected($$update public.melodies set name = 'Dos'$$), 1::bigint, 'dueña: edita una melodía del emisor');
select lives_ok($$update public.reminders set melody_id = (select id from public.melodies)
  where id = 'a0000000-0000-0000-0000-000000000001'$$, 'dueña: elige la melodía de una alarma');
select lives_ok($$update public.device_settings set message_melody = (select id from public.melodies)$$,
  'dueña: elige la melodía de los mensajes');
select throws_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  select 'cucu-001', 'x', 'x', '{880,500}' from generate_series(1, 10)$$, '23514', null, 'no hay más de 10 melodías');

-- ---------- Cuenta autenticada sin perfil ----------
select pg_temp.login(:'intruso');
select is((select count(*) from public.reminders) + (select count(*) from public.messages)
  + (select count(*) from public.profiles) + (select count(*) from public.device_settings)
  + (select count(id) from public.devices) + (select count(id) from public.alarm_events)
  + (select count(*) from public.countdowns) + (select count(*) from public.melodies),
  0::bigint, 'sin perfil: no ve nada');
select is_empty('select * from public.current_alarm()', 'sin perfil: no ve alarmas');
select throws_ok('select public.set_display(false)', '42501', null, 'sin perfil: no cambia la pantalla');
select throws_ok($$select public.stop_alarm('b0000000-0000-0000-0000-000000000001')$$, '42501', null,
  'sin perfil: no apaga alarmas');
select throws_ok($$insert into public.reminders (device_id, local_date, local_time)
  values ('cucu-001', '2099-01-01', '09:00')$$, null, null, 'sin perfil: no crea recordatorios');
select throws_ok($$insert into public.countdowns (device_id, name, target_date)
  values ('cucu-001', 'x', '2099-01-01')$$, null, null, 'sin perfil: no crea cuentas regresivas');
select throws_ok($$insert into public.melodies (device_id, name, rtttl, notes)
  values ('cucu-001', 'x', 'x', '{880,500}')$$, null, null, 'sin perfil: no crea melodías');

-- ---------- Sin sesión y sincronización ----------
reset role;
set local role anon;
select throws_ok('select 1 from public.reminders', '42501', null, 'sin sesión: no accede a recordatorios');
select throws_ok('select 1 from public.countdowns', '42501', null, 'sin sesión: no accede a cuentas regresivas');
reset role;
insert into public.reminders (id, device_id, created_by, text, local_date, local_time, repeat, weekdays, paused) values
  ('a0000000-0000-0000-0000-000000000011', 'cucu-001', :'duena', 'vencido', '2020-01-01', '09:00', 'una_vez', null, false),
  ('a0000000-0000-0000-0000-000000000012', 'cucu-001', :'duena', 'pausado', '2099-01-01', '09:00', 'una_vez', null, true),
  ('a0000000-0000-0000-0000-000000000013', 'cucu-001', :'duena', 'semanal', '2020-01-01', '07:05', 'semanal', 31, false);
create temp table poll as select public.device_poll('cucu-001', 0, true) j;
select ok((select j #> '{sync,reminders}' @> '[{"text":"semanal","time":"07:05","repeat":"semanal","weekdays":31}]' from poll),
  'sincroniza los recordatorios activos con todos sus datos');
select ok((select j #> '{sync,settings}' @> '{"night_start":"23:00","night_end":"08:00","display_on":true}' from poll),
  'sincroniza la configuración');
select is((select j #> '{sync,countdowns}' from poll),
  '[{"name":"Viaje al sur","date":"2099-01-10","time":"09:00"},{"name":"Navidad","date":"2099-12-25","time":"09:00"}]'::jsonb,
  'sincroniza las cuentas vigentes, de la más próxima a la más lejana');
select is((select j #> '{sync,settings,replies}' from poll), '[]'::jsonb, 'sincroniza las respuestas');
select is((select j #>> '{sync,melodies,0,notes}' from poll), '880,500,0,100', 'sincroniza las melodías');
select ok((select j #> '{sync,settings,message_melody}' = j #> '{sync,melodies,0,id}' from poll),
  'sincroniza la melodía de los mensajes');
select ok((select j::text !~ 'vencido|pausado' from poll), 'no sincroniza vencidos ni pausados');
select is((select j ->> 'stop' from poll), 'b0000000-0000-0000-0000-000000000001', 'entrega la orden de apagar');
select is((select public.device_poll('cucu-001', sync_version, true) -> 'sync' from public.devices), null,
  'con la versión al día no repite la sincronización');
create temp table antes as select sync_version v from public.devices;
update public.reminders set paused = true where id = 'a0000000-0000-0000-0000-000000000002';
select is((select sync_version from public.devices), (select v + 1 from antes), 'editar un recordatorio sube la versión');
delete from public.countdowns where name = 'Navidad';
select is((select sync_version from public.devices), (select v + 2 from antes), 'borrar una cuenta sube la versión');
delete from public.melodies;
select is((select count(*) from public.reminders where melody_id is not null)
  + (select count(*) from public.device_settings where message_melody is not null), 0::bigint,
  'borrar una melodía deja la original en su lugar');
select is((select count(*) from pg_class where relnamespace = 'public'::regnamespace and relkind = 'r' and not relrowsecurity),
  0::bigint, 'todas las tablas públicas tienen RLS');

select * from finish();
rollback;
