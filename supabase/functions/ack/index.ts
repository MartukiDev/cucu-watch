// POST /ack {"message_id": "..."}                El dispositivo ya guardó el mensaje.
// POST /ack {"message_id": "...", "read": true}  Además, alguien lo marcó como leído en el reloj.
// POST /ack {..., "read": true, "reply": "Te amo ♥"}  Y eligió una respuesta. Solo vale la primera.
// Repetir cualquiera no tiene efecto y también responde 200.
import { db, isUuid, json, serveDevice } from "../_shared/device.ts";

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);
  const id = body?.message_id;
  if (!isUuid(id)) return json({ error: "message_id inválido" }, 400);

  const reply = body.reply;
  if (reply !== undefined && (body.read !== true || typeof reply !== "string" || !reply.trim() || [...reply].length > 18)) {
    return json({ error: "Respuesta inválida" }, 400);
  }

  const now = new Date().toISOString();
  const updated = await db.from("messages")
    .update({ status: "entregado", delivered_at: now })
    .eq("id", id).eq("device_id", deviceId).eq("status", "pendiente").select("id");
  if (updated.error) throw updated.error;
  if (updated.data.length === 0) {
    const existing = await db.from("messages").select("id").eq("id", id).eq("device_id", deviceId).maybeSingle();
    if (existing.error) throw existing.error;
    if (!existing.data) return json({ error: "Mensaje no encontrado" }, 404);
  }
  if (body.read === true) {
    const read = await db.from("messages").update({ read_at: now })
      .eq("id", id).eq("device_id", deviceId).is("read_at", null);
    if (read.error) throw read.error;
  }
  if (reply !== undefined) {
    const replied = await db.from("messages").update({ reply }).eq("id", id).eq("device_id", deviceId).is("reply", null);
    if (replied.error) throw replied.error;
  }
  return json({ ok: true });
});
