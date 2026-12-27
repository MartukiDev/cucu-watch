"use server";

import { revalidatePath } from "next/cache";
import { redirect } from "next/navigation";
import { paginate } from "@/lib/lcd";
import { KINDS, type Kind } from "@/lib/kinds";
import { nextOccurrence, nowInChile, REMINDER_MAX, type Reminder, type Repeat } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";

export type SaveState = { error?: string };

const REPEATS: Repeat[] = ["una_vez", "diaria", "semanal", "anual"];
const DATE = /^\d{4}-\d{2}-\d{2}$/;
const TIME = /^([01]\d|2[0-3]):[0-5]\d$/;

function explain(error: { code?: string; message: string }): string {
  if (error.code === "23514" && error.message.includes("50")) {
    return "Ya hay 50 entre alarmas y recordatorios activos. Borra o pausa alguno para agregar otro.";
  }
  if (error.code === "23503") return "Esa melodía ya no existe. Recarga la página y elige otra.";
  console.error(error);
  return "No se pudo guardar. Inténtalo otra vez.";
}

export async function saveReminder(kind: Kind, id: string | null, _: SaveState, form: FormData): Promise<SaveState> {
  const now = nowInChile();
  const text = kind === "recordatorio"
    ? String(form.get("text") ?? "").normalize("NFC").trim().replace(/\s+/g, " ")
    : null;
  const repeat = form.get("repeat") as Repeat;
  const time = String(form.get("time") ?? "");
  const needsDate = repeat === "una_vez" || repeat === "anual";
  const date = needsDate ? String(form.get("date") ?? "") : now.slice(0, 10);
  const weekdays = form.getAll("weekday").reduce((mask, day) => mask | (1 << Number(day)), 0) & 127;

  if (text === "") return { error: "Escribe qué quieres recordar." };
  if (!REPEATS.includes(repeat)) return { error: "Elige cuándo se repite." };
  if (!TIME.test(time)) return { error: "Elige una hora." };
  if (!DATE.test(date) || Number.isNaN(Date.parse(date))) return { error: "Elige una fecha." };
  if (repeat === "semanal" && !weekdays) return { error: "Elige al menos un día." };
  if (text && [...text].length > REMINDER_MAX) return { error: `El texto puede tener hasta ${REMINDER_MAX} caracteres.` };
  if (text && paginate(text).length === 0) return { error: "El reloj no puede mostrar ese texto. Agrega algunas palabras." };

  const melody = String(form.get("melody") ?? "") || null;
  const values = {
    melody_id: melody, text, repeat, local_date: date, local_time: time, weekdays: repeat === "semanal" ? weekdays : null,
  };
  if (repeat === "una_vez" && !nextOccurrence({ ...values, paused: false } as Reminder, now)) {
    return { error: "Esa fecha y hora ya pasaron." };
  }

  const supabase = await createClient();
  const profile = await getProfile();
  // "Compartir" solo existe para los de ella; nadie más puede cambiarlo (lo exige la base).
  const privacy = form.has("privacy") && profile?.role === "duena" ? { shared: form.get("shared") === "on" } : {};
  if (id) {
    const { data, error } = await supabase.from("reminders").update({ ...values, ...privacy }).eq("id", id).select("id");
    if (error) return { error: explain(error) };
    if (data.length === 0) return { error: "Ya no existe o dejó de estar compartido." };
  } else {
    const { data: device } = await supabase.from("devices").select("id").limit(1).maybeSingle();
    if (!device) return { error: "No se encontró el reloj." };
    const { error } = await supabase.from("reminders").insert({ ...values, ...privacy, device_id: device.id });
    if (error) return { error: explain(error) };
  }
  revalidatePath("/", "layout");
  redirect(KINDS[kind].path);
}

export async function setPaused(id: string, paused: boolean): Promise<SaveState> {
  const supabase = await createClient();
  const { error } = await supabase.from("reminders").update({ paused }).eq("id", id);
  if (error) return { error: explain(error) };
  revalidatePath("/", "layout");
  return {};
}

export async function deleteReminder(kind: Kind, id: string): Promise<SaveState> {
  const supabase = await createClient();
  const { data, error } = await supabase.from("reminders").delete().eq("id", id).select("id");
  if (error || data.length === 0) return { error: "No se pudo borrar. Inténtalo otra vez." };
  revalidatePath("/", "layout");
  redirect(KINDS[kind].path);
}
