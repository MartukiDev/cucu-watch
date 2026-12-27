// Prueba pull y ack contra Supabase LOCAL (requiere `supabase functions serve`).
import assert from "node:assert/strict";
import { before, test } from "node:test";
import { createClient } from "@supabase/supabase-js";

const url = process.env.NEXT_PUBLIC_SUPABASE_URL;
if (!["127.0.0.1", "localhost"].includes(new URL(url).hostname)) throw new Error("Solo contra Supabase local");
const emisor = createClient(url, process.env.NEXT_PUBLIC_SUPABASE_PUBLISHABLE_KEY, { auth: { persistSession: false } });
const device = { "x-device-id": "cucu-001", "x-device-token": "token-local" };
const pull = async (query = "wait=0", headers = device) => {
  const r = await fetch(`${url}/functions/v1/pull?${query}`, { headers });
  return { status: r.status, body: await r.json() };
};
const ack = async (message_id) =>
  (await fetch(`${url}/functions/v1/ack`, { method: "POST", headers: device, body: JSON.stringify({ message_id }) })).status;
const send = async (text) => {
  const { data, error } = await emisor.from("messages").insert({ device_id: "cucu-001", text }).select("id").single();
  assert.ifError(error);
  return data.id;
};

before(async () => {
  assert.ifError((await emisor.auth.signInWithPassword({ email: "emisor@cucu.local", password: "cucu-local-123" })).error);
  for (let m; (m = (await pull()).body.message); ) await ack(m.id); // parte sin pendientes
});

test("rechaza credenciales incorrectas", async () => {
  assert.equal((await pull("wait=0", {})).status, 401);
  assert.equal((await pull("wait=0", { ...device, "x-device-token": "malo" })).status, 401);
  assert.equal((await pull("wait=0", { ...device, "x-device-id": "otro" })).status, 401);
});

test("entrega en orden, repite hasta el ACK y no pierde ninguno", async () => {
  const ids = [await send("uno"), await send("dos"), await send("tres")];
  for (const [i, id] of ids.entries()) {
    assert.equal((await pull()).body.message.id, id);
    if (i === 0) assert.equal((await pull()).body.message.id, id, "sin ACK se vuelve a entregar");
    assert.equal(await ack(id), 200);
  }
  assert.deepEqual((await pull()).body, {});
  const { data } = await emisor.from("messages").select("status, delivered_at").in("id", ids);
  assert.ok(data.every((m) => m.status === "entregado" && m.delivered_at));
});

test("un ACK repetido no cambia la hora de entrega", async () => {
  const id = await send("ack doble");
  const read = async () => (await emisor.from("messages").select("delivered_at").eq("id", id).single()).data.delivered_at;
  assert.equal(await ack(id), 200);
  const first = await read();
  assert.equal(await ack(id), 200);
  assert.equal(await read(), first);
});

test("ACK inválido o desconocido", async () => {
  assert.equal(await ack("no-uuid"), 400);
  assert.equal(await ack("00000000-0000-0000-0000-000000000000"), 404);
});

test("marcar como leído guarda la primera hora, incluso si se perdió el ACK", async () => {
  const id = await send("leer");
  const state = async () => (await emisor.from("messages").select("status, delivered_at, read_at").eq("id", id).single()).data;
  const read = () => fetch(`${url}/functions/v1/ack`, {
    method: "POST", headers: device, body: JSON.stringify({ message_id: id, read: true }),
  });
  assert.equal((await state()).read_at, null);
  assert.equal((await read()).status, 200);
  const first = await state();
  assert.equal(first.status, "entregado");
  assert.ok(first.delivered_at && first.read_at);
  assert.equal((await read()).status, 200);
  assert.deepEqual(await state(), first);
});

test("responder desde el reloj: solo vale la primera respuesta", async () => {
  const id = await send("¿vienes?");
  const post = async (body) => (await fetch(`${url}/functions/v1/ack`, {
    method: "POST", headers: device, body: JSON.stringify({ message_id: id, ...body }),
  })).status;
  const state = async () => (await emisor.from("messages").select("status, read_at, reply").eq("id", id).single()).data;
  for (const reply of ["", "  ", 5, null, "1234567890123456789"]) assert.equal(await post({ read: true, reply }), 400);
  assert.equal(await post({ reply: "Ya voy" }), 400, "responder implica haber leído");
  assert.equal((await state()).status, "pendiente", "lo inválido no cambia nada");
  assert.equal(await post({ read: true }), 200);
  assert.equal((await state()).reply, null);
  assert.equal(await post({ read: true, reply: "Yo también ♥" }), 200);
  const first = await state();
  assert.equal(first.reply, "Yo también ♥");
  assert.ok(first.read_at);
  assert.equal(await post({ read: true, reply: "Jajaja" }), 200);
  assert.deepEqual(await state(), first);
});

test("las respuestas y las cuentas regresivas llegan al reloj", async () => {
  const { sync: before } = (await pull("wait=0&v=0")).body;
  assert.ok(Array.isArray(before.settings.replies) && Array.isArray(before.countdowns));
  const { data, error } = await emisor.from("countdowns")
    .insert({ device_id: "cucu-001", name: "Viaje ♥", target_date: "2099-03-01" }).select("id").single();
  assert.ifError(error);
  const { sync } = (await pull(`wait=0&v=${before.version}`)).body;
  assert.deepEqual(sync.countdowns.at(-1), { name: "Viaje ♥", date: "2099-03-01", time: "09:00" });
  assert.ifError((await emisor.from("countdowns").update({ alert_time: null }).eq("id", data.id)).error);
  const quiet = (await pull(`wait=0&v=${sync.version}`)).body.sync.countdowns.at(-1);
  assert.deepEqual(quiet, { name: "Viaje ♥", date: "2099-03-01" }, "sin hora no suena");
  assert.ifError((await emisor.from("countdowns").delete().eq("id", data.id)).error);
});

test("una alarma puesta en el reloj queda privada, a nombre de la dueña", async () => {
  const duena = createClient(url, process.env.NEXT_PUBLIC_SUPABASE_PUBLISHABLE_KEY, { auth: { persistSession: false } });
  assert.ifError((await duena.auth.signInWithPassword({ email: "duena@cucu.local", password: "cucu-local-123" })).error);
  const create = async (alarm, headers = device) =>
    (await fetch(`${url}/functions/v1/alarm`, { method: "POST", headers, body: JSON.stringify({ create: alarm }) })).status;
  const alarm = { id: crypto.randomUUID(), date: "2099-01-01", time: "07:05", repeat: "diaria" };
  assert.equal(await create(alarm, {}), 401);
  assert.equal(await create(alarm), 200);
  const { sync } = (await pull("wait=0&v=0")).body;
  assert.equal(sync.reminders.find((r) => r.id === alarm.id).time, "07:05");
  assert.equal(await create(alarm), 200, "repetirla no la duplica");
  assert.equal((await pull("wait=0&v=0")).body.sync.version, sync.version, "ni vuelve a sincronizar");
  const { data: [saved] } = await duena.from("reminders").select("text, shared, repeat").eq("id", alarm.id);
  assert.deepEqual(saved, { text: null, shared: false, repeat: "diaria" });
  assert.deepEqual((await emisor.from("reminders").select("id").eq("id", alarm.id)).data, []);
  for (const bad of [{ id: "x" }, { date: "ayer" }, { time: "25:00" }, { repeat: "semanal" }])
    assert.equal(await create({ ...alarm, ...bad }), 400);
  assert.ifError((await duena.from("reminders").delete().eq("id", alarm.id)).error);
});

test("el reloj apaga y prende alarmas, y solo ve las pausadas si las pide", async () => {
  const update = async (alarm) =>
    (await fetch(`${url}/functions/v1/alarm`, { method: "POST", headers: device, body: JSON.stringify({ update: alarm }) })).status;
  const { data: { id }, error } = await emisor.from("reminders")
    .insert({ device_id: "cucu-001", local_date: "2099-01-01", local_time: "09:00" }).select("id").single();
  assert.ifError(error);
  const find = async (query) => (await pull(`wait=0&v=0${query}`)).body.sync.reminders.find((r) => r.id === id);
  assert.equal((await find("&paused=1")).paused, undefined);
  assert.equal(await update({ id, paused: true }), 200);
  assert.equal(await find(""), undefined, "el firmware anterior no la recibe");
  assert.equal((await find("&paused=1")).paused, true);
  assert.equal(await update({ id, paused: false, date: "2099-02-02" }), 200);
  assert.equal((await find("")).date, "2099-02-02");
  assert.equal(await update({ id, paused: "no" }), 400);
  assert.equal(await update({ id, paused: true, date: "ayer" }), 400);
  assert.equal(await update({ id: crypto.randomUUID(), paused: true }), 404);
  const remove = async (headers) =>
    (await fetch(`${url}/functions/v1/alarm`, { method: "POST", headers, body: JSON.stringify({ delete: id }) })).status;
  assert.equal(await remove({}), 401);
  assert.equal(await remove(device), 200);
  assert.deepEqual((await emisor.from("reminders").select("id").eq("id", id)).data, []);
  assert.equal(await remove(device), 200, "borrarla otra vez no es un error");
});

test("el reloj cambia la configuración, solo los campos enviados", async () => {
  const change = async (body, headers = device) =>
    (await fetch(`${url}/functions/v1/settings`, { method: "POST", headers, body: JSON.stringify(body) })).status;
  const columns = "night_start, night_end, night_display_off, display_on, display_on_at";
  const read = async () => (await emisor.from("device_settings").select(columns).single()).data;
  const before = await read();
  assert.equal(await change({ night_start: "22:15" }, {}), 401);
  assert.equal(await change({ night_start: "22:15" }), 200);
  assert.deepEqual(await read(), { ...before, night_start: "22:15:00" });
  assert.equal(await change({ display_on: false }), 200);
  assert.equal((await read()).display_on, false);
  const at = Math.floor(Date.now() / 1000) - 600;
  assert.equal(await change({ display_on: true, display_on_at: at }), 200);
  assert.equal(Date.parse((await read()).display_on_at), at * 1000);
  for (const bad of [{}, { night_end: "24:00" }, { night_display_off: 1 }, { city_name: "x" }])
    assert.equal(await change(bad), 400);
  const { night_start, night_end, night_display_off } = before;
  await emisor.from("device_settings").update({ night_start, night_end, night_display_off }).eq("device_id", "cucu-001");
});

test("elegir melodías en el reloj", async () => {
  const post = async (path, body) =>
    (await fetch(`${url}/functions/v1/${path}`, { method: "POST", headers: device, body: JSON.stringify(body) })).status;
  const { data: melody, error } = await emisor.from("melodies")
    .insert({ device_id: "cucu-001", name: "Prueba", rtttl: "x:d=4:a", notes: [880, 500] }).select("id").single();
  assert.ifError(error);
  const { data: { id } } = await emisor.from("reminders")
    .insert({ device_id: "cucu-001", local_date: "2099-01-01", local_time: "09:00" }).select("id").single();
  const sync = async () => (await pull("wait=0&v=0&paused=1")).body.sync;
  const chosen = async () => (await sync()).reminders.find((r) => r.id === id).melody;
  assert.equal(await chosen(), undefined);
  assert.equal(await post("alarm", { update: { id, paused: false, melody: melody.id } }), 200);
  assert.equal(await chosen(), melody.id);
  assert.equal(await post("alarm", { update: { id, paused: true } }), 200);
  assert.equal(await chosen(), melody.id, "el firmware anterior no la cambia");
  assert.equal(await post("alarm", { update: { id, paused: false, melody: "x" } }), 400);
  assert.equal(await post("settings", { message_melody: melody.id }), 200);
  assert.equal((await sync()).settings.message_melody, melody.id);
  assert.deepEqual((await sync()).melodies.at(-1), { id: melody.id, name: "Prueba", notes: "880,500" });
  assert.ifError((await emisor.from("melodies").delete().eq("id", melody.id)).error);
  assert.equal((await sync()).settings.message_melody, undefined);
  assert.equal(await post("alarm", { update: { id, paused: false, melody: melody.id } }), 200, "ya borrada: usa la original");
  assert.equal(await chosen(), undefined);
  assert.equal(await post("settings", { message_melody: melody.id }), 200);
  assert.equal(await post("settings", { message_melody: 5 }), 400);
  await emisor.from("reminders").delete().eq("id", id);
});

test("con la cola llena no entrega mensajes", async () => {
  const id = await send("espera");
  assert.deepEqual((await pull("wait=0&messages=0")).body, {});
  assert.equal(await ack(id), 200);
});

test("un mensaje enviado durante la espera llega en pocos segundos", async () => {
  const started = Date.now();
  const waiting = pull("wait=15");
  await new Promise((r) => setTimeout(r, 1000));
  const id = await send("en vivo");
  assert.equal((await waiting).body.message.id, id);
  assert.ok(Date.now() - started < 6000);
  await ack(id);
});

test("sincroniza recordatorios, avisa la alarma y entrega la orden de apagar", async () => {
  const post = async (body) => {
    const r = await fetch(`${url}/functions/v1/alarm`, { method: "POST", headers: device, body: JSON.stringify(body) });
    return { status: r.status, body: await r.json() };
  };
  const { sync: before } = (await pull("wait=0&v=0")).body;
  const waiting = pull(`wait=15&v=${before.version}`);
  const { data: reminder, error } = await emisor.from("reminders")
    .insert({ device_id: "cucu-001", text: "agua", local_date: "2099-01-01", local_time: "09:00" }).select("id").single();
  assert.ifError(error);
  const { sync } = (await waiting).body;
  assert.ok(sync.version > before.version);
  assert.equal(sync.reminders.find((r) => r.id === reminder.id).time, "09:00");

  const start = { reminder_id: reminder.id, occurrence: "2099-01-01T09:00" };
  const { id } = (await post(start)).body;
  assert.equal((await post(start)).body.id, id, "repetir el aviso no duplica la alarma");
  const { data: [current] } = await emisor.rpc("current_alarm");
  assert.equal(current.id, id);
  assert.equal(current.text, "agua");

  const started = Date.now();
  const stopping = pull(`wait=15&v=${sync.version}`);
  await new Promise((r) => setTimeout(r, 500));
  assert.equal((await emisor.rpc("stop_alarm", { alarm_id: id })).data, true);
  assert.equal((await stopping).body.stop, id);
  assert.ok(Date.now() - started < 3000, "la orden llega en menos de 3 s");
  assert.equal((await post({ ended: id })).status, 200);
  assert.deepEqual((await emisor.rpc("current_alarm")).data, []);
  assert.deepEqual((await pull(`wait=0&v=${sync.version}`)).body, {});

  assert.equal((await post({ reminder_id: "x", occurrence: "ayer" })).status, 400);
  assert.equal((await post({ ...start, reminder_id: "00000000-0000-0000-0000-000000000000" })).status, 404);
  await emisor.from("reminders").delete().eq("id", reminder.id);
});

test("pull actualiza la última conexión", async () => {
  const { data } = await emisor.from("devices").select("last_seen").single();
  assert.ok(Date.now() - new Date(data.last_seen) < 60000);
});
