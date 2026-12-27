-- Ella marca un mensaje como leído presionando el encoder del reloj.
-- `status` no cambia: el firmware y la web anteriores siguen funcionando.
alter table public.messages add column read_at timestamptz;
alter table public.messages add constraint read_only_if_delivered check (read_at is null or status = 'entregado');
comment on column public.messages.read_at is 'La escribe solo el reloj, por la función ack.';
