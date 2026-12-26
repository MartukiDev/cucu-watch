import { createClient, type SupabaseClient } from "jsr:@supabase/supabase-js@2";

// Las claves nuevas llegan en SUPABASE_SECRET_KEYS; la antigua queda de respaldo.
const secretKey: string =
  JSON.parse(Deno.env.get("SUPABASE_SECRET_KEYS") ?? "{}").default ??
    Deno.env.get("SUPABASE_SERVICE_ROLE_KEY")!;

export const db: SupabaseClient = createClient(Deno.env.get("SUPABASE_URL")!, secretKey, {
  auth: { persistSession: false, autoRefreshToken: false },
});

export const json = (body: unknown, status = 200) =>
  Response.json(body, { status, headers: { "Cache-Control": "no-store" } });

async function sha256(text: string): Promise<string> {
  const hash = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text));
  return Array.from(new Uint8Array(hash), (b) => b.toString(16).padStart(2, "0")).join("");
}

/** Id del dispositivo si las credenciales son correctas; si no, null. */
async function authenticate(req: Request): Promise<string | null> {
  const id = req.headers.get("x-device-id");
  const token = req.headers.get("x-device-token");
  if (!id || !token) return null;
  const { data, error } = await db.from("devices").select("token_hash").eq("id", id).maybeSingle();
  if (error) throw error;
  return data && data.token_hash === await sha256(token) ? id : null;
}

/** Envuelve una función del dispositivo: método, autenticación y errores. */
export function serveDevice(method: string, handler: (req: Request, deviceId: string) => Promise<Response>) {
  Deno.serve(async (req) => {
    try {
      if (req.method !== method) return json({ error: "Método no permitido" }, 405);
      const deviceId = await authenticate(req);
      if (!deviceId) return json({ error: "No autorizado" }, 401);
      return await handler(req, deviceId);
    } catch (error) {
      console.error(error);
      return json({ error: "Error interno" }, 500);
    }
  });
}

const UUID = /^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i;
export const isUuid = (value: unknown): value is string => typeof value === "string" && UUID.test(value);
