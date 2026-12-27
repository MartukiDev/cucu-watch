// POST /alarm
//   {"reminder_id": "...", "occurrence": "2026-12-26T09:00"}  empezó a sonar -> {"id": "..."}
//   {"ended": "<id>"}                                         dejó de sonar  -> {"ok": true}
//   {"create": {"id", "date", "time", "repeat"}}              alarma puesta en el reloj -> {"ok": true}
//   {"update": {"id", "paused", "date"?, "melody"?}}         prendida, apagada o con otra melodía en el reloj -> {"ok": true}
//   {"delete": "<id>"}                                        borrada en el reloj -> {"ok": true}
// Todas se pueden repetir sin efecto.
import { db, isUuid, json, serveDevice } from "../_shared/device.ts";

const OCCURRENCE = /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}$/;
const DATE = /^\d{4}-\d{2}-\d{2}$/;
const TIME = /^([01]\d|2[0-3]):[0-5]\d$/;

// Queda a nombre de la dueña, y por eso privada: emisor no la ve en la web.
async function createAlarm(deviceId: string, alarm: Record<string, unknown>): Promise<Response> {
  const { id, date, time, repeat } = alarm;
  if (!isUuid(id) || typeof date !== "string" || !DATE.test(date) || typeof time !== "string" || !TIME.test(time) ||
    (repeat !== "una_vez" && repeat !== "diaria")) {
    return json({ error: "Alarma inválida" }, 400);
  }
  const owner = await db.from("profiles").select("id").eq("role", "duena").single();
  if (owner.error) throw owner.error;
  const { error } = await db.from("reminders").upsert(
    { id, device_id: deviceId, created_by: owner.data.id, local_date: date, local_time: time, repeat },
    { onConflict: "id", ignoreDuplicates: true },
  );
  if (error?.code === "23514") return json({ error: error.message }, 409); // máximo de activos
  if (error) throw error;
  return json({ ok: true });
}

// date: al prender una de una sola vez que ya pasó, el reloj la mueve a su próximo horario.
async function updateAlarm(deviceId: string, alarm: Record<string, unknown>): Promise<Response> {
  const { id, paused, date, melody } = alarm;
  if (!isUuid(id) || typeof paused !== "boolean" ||
    (melody !== undefined && melody !== null && !isUuid(melody)) ||
    (date !== undefined && (typeof date !== "string" || !DATE.test(date)))) {
    return json({ error: "Alarma inválida" }, 400);
  }
  const update = (melody_id: unknown) =>
    db.from("reminders").update({ paused, ...(date ? { local_date: date } : {}), ...(melody_id !== undefined ? { melody_id } : {}) })
      .eq("id", id).eq("device_id", deviceId).select("id");
  let { data, error } = await update(melody);
  if (error?.code === "23503") ({ data, error } = await update(null)); // borraron la melodía: suena la original
  if (error?.code === "23514") return json({ error: error.message }, 409);
  if (error) throw error;
  return data?.length ? json({ ok: true }) : json({ error: "Alarma no encontrada" }, 404);
}

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);

  if (body?.create && typeof body.create === "object") return await createAlarm(deviceId, body.create);

  if (body?.update && typeof body.update === "object") return await updateAlarm(deviceId, body.update);

  if (isUuid(body?.delete)) {
    const { error } = await db.from("reminders").delete().eq("id", body.delete).eq("device_id", deviceId);
    if (error) throw error;
    return json({ ok: true });
  }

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
