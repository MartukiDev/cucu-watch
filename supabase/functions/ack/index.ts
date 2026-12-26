// POST /ack {"message_id": "..."}
// El dispositivo ya guardó el mensaje. Repetir el ACK no tiene efecto y también responde 200.
import { db, json, serveDevice } from "../_shared/device.ts";

const UUID = /^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i;

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);
  const id = body?.message_id;
  if (typeof id !== "string" || !UUID.test(id)) return json({ error: "message_id inválido" }, 400);

  const updated = await db.from("messages")
    .update({ status: "entregado", delivered_at: new Date().toISOString() })
    .eq("id", id).eq("device_id", deviceId).eq("status", "pendiente").select("id");
  if (updated.error) throw updated.error;
  if (updated.data.length === 0) {
    const existing = await db.from("messages").select("id").eq("id", id).eq("device_id", deviceId).maybeSingle();
    if (existing.error) throw existing.error;
    if (!existing.data) return json({ error: "Mensaje no encontrado" }, 404);
  }
  return json({ ok: true });
});
