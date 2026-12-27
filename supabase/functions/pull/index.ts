// GET /pull?wait=50&messages=1&v=12
// Long-poll del dispositivo. Responde apenas hay algo nuevo, o {} al vencer la espera:
//   message: siguiente mensaje pendiente (se repite hasta el ACK)
//   sync:    recordatorios activos, si la versión del dispositivo (v) no es la actual
//   stop:    id de la alarma que alguien pidió apagar desde la web
// paused=1: incluye los recordatorios pausados, marcados con paused.
// messages=0: el dispositivo tiene su cola llena; los mensajes siguen pendientes aquí.
import { db, json, serveDevice } from "../_shared/device.ts";

const MAX_WAIT_S = 50; // el plan gratuito corta a los 150 s
const CHECK_MS = 2000;
const CHECK_RINGING_MS = 1000;

serveDevice("GET", async (req, deviceId) => {
  const params = new URL(req.url).searchParams;
  const number = (name: string, fallback: number | null) => {
    const value = Number(params.get(name) ?? NaN);
    return Number.isFinite(value) ? value : fallback;
  };
  const deadline = Date.now() + 1000 * Math.min(Math.max(number("wait", MAX_WAIT_S)!, 0), MAX_WAIT_S);
  const query = {
    p_device: deviceId, p_version: number("v", null),
    p_messages: params.get("messages") !== "0", p_paused: params.get("paused") === "1",
  };

  const seen = await db.from("devices").update({ last_seen: new Date().toISOString() }).eq("id", deviceId);
  if (seen.error) throw seen.error;

  while (!req.signal.aborted) {
    const { data, error } = await db.rpc("device_poll", query);
    if (error) throw error;
    const { ringing, ...news } = data;
    if (Object.keys(news).length > 0) return json(news);
    const left = deadline - Date.now();
    if (left <= 0) break;
    await new Promise((resolve) => setTimeout(resolve, Math.min(ringing ? CHECK_RINGING_MS : CHECK_MS, left)));
  }
  return json({});
});
