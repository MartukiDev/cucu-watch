"use server";

import { revalidatePath } from "next/cache";
import { redirect } from "next/navigation";
import { cleanName, flatten, nameError, parseRtttl } from "@/lib/melody";
import { createClient } from "@/lib/supabase/server";

export type SaveState = { error?: string; saved?: number };

// RLS exige ser una de las dos cuentas. Las notas se calculan aquí, no en el navegador.
export async function saveMelody(id: string | null, _: SaveState, form: FormData): Promise<SaveState> {
  const name = cleanName(String(form.get("name") ?? ""));
  const rtttl = String(form.get("rtttl") ?? "").trim();
  const badName = nameError(name);
  if (badName) return { error: badName };
  if (rtttl.length > 2000) return { error: "El código es demasiado largo." };
  const parsed = parseRtttl(rtttl);
  if ("error" in parsed) return { error: parsed.error };

  const supabase = await createClient();
  const values = { name, rtttl, notes: flatten(parsed.notes) };
  let result;
  if (id) {
    result = await supabase.from("melodies").update(values).eq("id", id).select("id");
  } else {
    const { data: device } = await supabase.from("devices").select("id").limit(1).maybeSingle();
    if (!device) return { error: "No se encontró el reloj." };
    result = await supabase.from("melodies").insert({ ...values, device_id: device.id }).select("id");
  }
  if (result.error?.code === "23514" && result.error.message.includes("máximo")) {
    return { error: "Ya hay 10 melodías. Borra una para agregar otra." };
  }
  if (result.error) {
    console.error(result.error);
    return { error: "No se pudo guardar. Inténtalo otra vez." };
  }
  if (result.data.length === 0) return { error: "Ya no existe. Quizás la borraron desde la otra cuenta." };
  revalidatePath("/", "layout");
  redirect("/melodias");
}

export async function deleteMelody(id: string): Promise<SaveState> {
  const supabase = await createClient();
  const { error } = await supabase.from("melodies").delete().eq("id", id);
  if (error) {
    console.error(error);
    return { error: "No se pudo borrar. Inténtalo otra vez." };
  }
  revalidatePath("/", "layout");
  redirect("/melodias");
}

/** "" vuelve a la original. */
export async function setMessageMelody(id: string): Promise<SaveState> {
  const supabase = await createClient();
  const { data, error } = await supabase.from("device_settings").update({ message_melody: id || null })
    .not("device_id", "is", null).select("device_id");
  if (error || data.length === 0) {
    console.error(error);
    return { error: "No se pudo cambiar la melodía. Inténtalo otra vez." };
  }
  revalidatePath("/melodias");
  return { saved: Date.now() };
}
