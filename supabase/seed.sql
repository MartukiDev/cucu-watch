-- SOLO para desarrollo local (`supabase db reset`). No se aplica al proyecto real.
-- Cuentas: emisor@cucu.local y duena@cucu.local, clave cucu-local-123.
-- Token del dispositivo: token-local
insert into auth.users (instance_id, id, aud, role, email, encrypted_password, email_confirmed_at,
  raw_app_meta_data, raw_user_meta_data, created_at, updated_at,
  confirmation_token, recovery_token, email_change, email_change_token_new)
select '00000000-0000-0000-0000-000000000000', u.id, 'authenticated', 'authenticated', u.email,
  extensions.crypt('cucu-local-123', extensions.gen_salt('bf')), now(),
  '{"provider":"email","providers":["email"]}', '{}', now(), now(), '', '', '', ''
from (values
  ('11111111-1111-1111-1111-111111111111'::uuid, 'emisor@cucu.local'),
  ('22222222-2222-2222-2222-222222222222'::uuid, 'duena@cucu.local'),
  ('33333333-3333-3333-3333-333333333333'::uuid, 'intruso@cucu.local') -- sin perfil, para las pruebas
) as u (id, email);

insert into auth.identities (id, user_id, provider_id, provider, identity_data, created_at, updated_at)
select gen_random_uuid(), id, id::text, 'email',
  jsonb_build_object('sub', id::text, 'email', email, 'email_verified', true), now(), now()
from auth.users;

insert into public.profiles (id, role, name) values
  ('11111111-1111-1111-1111-111111111111', 'emisor', 'Emisor'),
  ('22222222-2222-2222-2222-222222222222', 'duena', 'Dueña');

insert into public.devices (id, token_hash)
values ('cucu-001', encode(extensions.digest('token-local', 'sha256'), 'hex'));
