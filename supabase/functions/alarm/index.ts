// POST /alarm
//   {"reminder_id": "...", "occurrence": "2026-12-26T09:00"}  empezó a sonar -> {"id": "..."}
//   {"ended": "<id>"}                                         dejó de sonar  -> {"ok": true}
// Ambas se pueden repetir sin efecto.
import { db, isUuid, json, serveDevice } from "../_shared/device.ts";

const OCCURRENCE = /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}$/;

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);

  if (isUuid(body?.ended)) {
    const { error } = await db.from("alarm_events").update({ ended_at: new Date().toISOString() })
      .eq("id", body.ended).eq("device_id", deviceId).is("ended_at", null);
    if (error) throw error;
    return json({ ok: true });
  }

  const { reminder_id, occurrence } = body ?? {};
  if (!isUuid(reminder_id) || typeof occurrence !== "string" || !OCCURRENCE.test(occurrence)) {
    return json({ error: "Solicitud inválida" }, 400);
  }
  const reminder = await db.from("reminders").select("id").eq("id", reminder_id).eq("device_id", deviceId).maybeSingle();
  if (reminder.error) throw reminder.error;
  if (!reminder.data) return json({ error: "Recordatorio no encontrado" }, 404);

  const { data, error } = await db.from("alarm_events")
    .upsert({ device_id: deviceId, reminder_id, occurrence }, { onConflict: "reminder_id,occurrence" })
    .select("id").single();
  if (error) throw error;
  return json({ id: data.id });
});
