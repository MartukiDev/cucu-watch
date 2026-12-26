// GET /pull?wait=50&messages=1
// Long-poll del dispositivo. Responde apenas hay algo nuevo, o {} al vencer la espera.
// messages=0: el dispositivo tiene su cola llena; los mensajes siguen pendientes aquí.
import { db, json, serveDevice } from "../_shared/device.ts";

const MAX_WAIT_S = 50; // el plan gratuito corta a los 150 s
const CHECK_MS = 2000;

serveDevice("GET", async (req, deviceId) => {
  const params = new URL(req.url).searchParams;
  const wait = Number(params.get("wait") ?? MAX_WAIT_S);
  const deadline = Date.now() + 1000 * Math.min(Math.max(Number.isFinite(wait) ? wait : MAX_WAIT_S, 0), MAX_WAIT_S);
  const wantsMessages = params.get("messages") !== "0";

  const seen = await db.from("devices").update({ last_seen: new Date().toISOString() }).eq("id", deviceId);
  if (seen.error) throw seen.error;

  while (!req.signal.aborted) {
    if (wantsMessages) {
      const { data, error } = await db.from("messages").select("id, text")
        .eq("device_id", deviceId).eq("status", "pendiente").order("seq").limit(1).maybeSingle();
      if (error) throw error;
      if (data) return json({ message: data });
    }
    const left = deadline - Date.now();
    if (left <= 0) break;
    await new Promise((resolve) => setTimeout(resolve, Math.min(CHECK_MS, left)));
  }
  return json({});
});
