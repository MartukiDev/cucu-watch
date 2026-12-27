"use server";

import { revalidatePath } from "next/cache";
import { cleanReply, REPLIES_MAX, replyError } from "@/lib/replies";
import { createClient } from "@/lib/supabase/server";

export type RepliesState = { error?: string; saved?: string[] };

export async function saveReplies(input: string[]): Promise<RepliesState> {
  if (!Array.isArray(input) || !input.every((r) => typeof r === "string")) return { error: "Respuestas inválidas." };
  const replies = input.map(cleanReply).filter(Boolean); // una fila vacía se quita
  if (replies.length > REPLIES_MAX) return { error: `El máximo es de ${REPLIES_MAX} respuestas.` };
  const bad = replies.find(replyError);
  if (bad) return { error: `"${bad}": ${replyError(bad)}` };

  const supabase = await createClient();
  const { data, error } = await supabase.from("device_settings").update({ replies }).not("device_id", "is", null).select("device_id");
  if (error || data.length === 0) {
    console.error(error);
    return { error: "No se pudo guardar. Inténtalo otra vez." };
  }
  revalidatePath("/mensajes/respuestas");
  return { saved: replies };
}
