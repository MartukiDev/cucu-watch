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
