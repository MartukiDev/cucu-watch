// Prueba la privacidad por HTTP, con sesiones reales, contra Supabase LOCAL.
import assert from "node:assert/strict";
import { after, before, test } from "node:test";
import { createClient } from "@supabase/supabase-js";

const url = process.env.NEXT_PUBLIC_SUPABASE_URL;
const key = process.env.NEXT_PUBLIC_SUPABASE_PUBLISHABLE_KEY;
if (!["127.0.0.1", "localhost"].includes(new URL(url).hostname)) {
  throw new Error("Estas pruebas escriben datos: solo corren contra Supabase local");
}
const client = () => createClient(url, key, { auth: { persistSession: false, autoRefreshToken: false } });
const emisor = client();
const duena = client();
const base = { device_id: "cucu-001", local_date: "2099-01-01", local_time: "09:00" };
let id;

before(async () => {
  for (const [c, email] of [[emisor, "emisor@cucu.local"], [duena, "duena@cucu.local"]]) {
    const { error } = await c.auth.signInWithPassword({ email, password: "cucu-local-123" });
    assert.ifError(error);
  }
  const { data, error } = await duena.from("reminders").insert({ ...base, text: "secreto" }).select().single();
  assert.ifError(error);
  id = data.id;
});
after(async () => {
  if (id) await duena.from("reminders").delete().eq("id", id);
});

test("un recordatorio de ella nace privado y el emisor no lo lee", async () => {
  const { data, error } = await emisor.from("reminders").select("*").eq("id", id);
  assert.ifError(error);
  assert.deepEqual(data, []);
});

test("el emisor lo ve solo mientras está compartido", async () => {
  assert.ifError((await duena.from("reminders").update({ shared: true }).eq("id", id)).error);
  assert.equal((await emisor.from("reminders").select("text").eq("id", id)).data[0]?.text, "secreto");
  assert.ifError((await duena.from("reminders").update({ shared: false }).eq("id", id)).error);
  assert.deepEqual((await emisor.from("reminders").select("text").eq("id", id)).data, []);
});

test("ella no puede enviar mensajes", async () => {
  const { error } = await duena.from("messages").insert({ device_id: "cucu-001", text: "x" });
  assert.equal(error?.code, "42501");
});

test("sin sesión no se lee nada", async () => {
  const { error } = await client().from("reminders").select("id");
  assert.equal(error?.code, "42501");
});

test("el registro público está desactivado", async () => {
  const { error } = await client().auth.signUp({ email: "nuevo@cucu.local", password: "una-clave-larga" });
  assert.equal(error?.code, "signup_disabled");
});
