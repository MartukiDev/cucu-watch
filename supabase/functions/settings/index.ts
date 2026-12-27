// POST /settings {"night_start"?, "night_end"?, "night_display_off"?, "display_on"?, "display_on_at"?, "message_melody"?}
// Configuración cambiada en el menú del reloj. Solo se escriben los campos enviados.
// display_on_at: instante (segundos UTC) en que se encendió la pantalla; acompaña a display_on = true.
import { db, isUuid, json, serveDevice } from "../_shared/device.ts";

const TIME = /^([01]\d|2[0-3]):[0-5]\d$/;

serveDevice("POST", async (req, deviceId) => {
  const body = await req.json().catch(() => null);
  const changes: Record<string, unknown> = {};
  for (const field of ["night_start", "night_end"]) {
    const value = body?.[field];
    if (value === undefined) continue;
    if (typeof value !== "string" || !TIME.test(value)) return json({ error: `${field} inválido` }, 400);
    changes[field] = value;
  }
  for (const field of ["night_display_off", "display_on"]) {
    const value = body?.[field];
    if (value === undefined) continue;
    if (typeof value !== "boolean") return json({ error: `${field} inválido` }, 400);
    changes[field] = value;
  }
  const melody = body?.message_melody;
  if (melody !== undefined) {
    if (melody !== null && !isUuid(melody)) return json({ error: "message_melody inválido" }, 400);
    changes.message_melody = melody;
  }
  if (Object.keys(changes).length === 0) return json({ error: "Nada que cambiar" }, 400);
  if (changes.display_on === true) {
    const at = Number(body.display_on_at) * 1000;
    changes.display_on_at = new Date(at > 0 ? Math.min(at, Date.now()) : Date.now()).toISOString();
  } else if (changes.display_on === false) {
    changes.display_on_at = null; // igual que set_display
  }

  const update = () => db.from("device_settings").update(changes).eq("device_id", deviceId);
  let { error } = await update();
  if (error?.code === "23503") { // borraron la melodía: suena la original
    changes.message_melody = null;
    ({ error } = await update());
  }
  if (error) throw error;
  return json({ ok: true });
});
