// POST /ack {"message_id": "..."}
// El dispositivo ya guardó el mensaje. Repetir el ACK no tiene efecto y también responde 200.
import { db, isUuid, json, serveDevice } from "../_shared/device.ts";

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);
  const id = body?.message_id;
  if (!isUuid(id)) return json({ error: "message_id inválido" }, 400);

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
