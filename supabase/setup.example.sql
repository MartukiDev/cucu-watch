-- Alta inicial del proyecto REAL. Se ejecuta una vez en el SQL Editor de Supabase,
-- después de crear las dos cuentas en Authentication > Users.
-- Reemplaza los valores en el editor; no guardes aquí los datos reales.
begin;
insert into public.profiles (id, role, name)
select id, 'emisor', 'TU NOMBRE' from auth.users where email = 'CORREO_EMISOR';
insert into public.profiles (id, role, name)
select id, 'duena', 'NOMBRE DE ELLA' from auth.users where email = 'CORREO_DUENA';
-- El hash lo entrega: node scripts/hash_token.mjs
insert into public.devices (id, token_hash) values ('cucu-001', 'HASH_DEL_TOKEN');
do $$ begin
  if (select count(*) from public.profiles) <> 2 then
    raise exception 'Faltan cuentas: revisa los dos correos';
  end if;
end $$;
commit;
