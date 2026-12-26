"use server";

import { revalidatePath } from "next/cache";
import { MESSAGE_MAX, paginate } from "@/lib/lcd";
import { createClient } from "@/lib/supabase/server";

export type SendState = { error?: string; sent?: number };

export async function sendMessage(state: SendState, form: FormData): Promise<SendState> {
  const text = String(form.get("text") ?? "").replaceAll("\r\n", "\n").normalize("NFC").trim();
  if (paginate(text).length === 0) return { error: "El reloj no puede mostrar este mensaje. Agrega algo de texto." };
  if ([...text].length > MESSAGE_MAX) return { error: `El máximo es de ${MESSAGE_MAX} caracteres.` };

  const supabase = await createClient();
  const { data: device } = await supabase.from("devices").select("id").limit(1).maybeSingle();
  // RLS solo deja insertar al emisor.
  const { error } = device
    ? await supabase.from("messages").insert({ device_id: device.id, text })
    : { error: new Error("No hay dispositivo") };
  if (error) {
    console.error(error);
    return { error: "No se pudo enviar. Tu mensaje sigue aquí; inténtalo otra vez." };
  }
  revalidatePath("/mensajes");
  return { sent: (state.sent ?? 0) + 1 };
}
