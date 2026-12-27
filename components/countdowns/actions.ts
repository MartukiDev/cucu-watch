"use server";

import { revalidatePath } from "next/cache";
import { redirect } from "next/navigation";
import { daysUntil, NAME_MAX, NAME_ROWS, nameLines } from "@/lib/countdown";
import { nowInChile } from "@/lib/reminders";
import { createClient } from "@/lib/supabase/server";

export type SaveState = { error?: string };

const DATE = /^\d{4}-\d{2}-\d{2}$/;
const TIME = /^([01]\d|2[0-3]):[0-5]\d$/;

// RLS exige ser una de las dos cuentas.
export async function saveCountdown(id: string | null, _: SaveState, form: FormData): Promise<SaveState> {
  const name = String(form.get("name") ?? "").normalize("NFC").trim().replace(/\s+/g, " ");
  const date = String(form.get("date") ?? "");
  const time = form.get("alert") === "on" ? String(form.get("time") ?? "") : null;
  if (!name) return { error: "Escribe un nombre." };
  const lines = nameLines(name).length;
  if (lines === 0) return { error: "El reloj no puede mostrar ese nombre. Agrega algunas letras." };
  if (lines > NAME_ROWS || [...name].length > NAME_MAX) return { error: "El nombre no cabe en dos filas del reloj. Acórtalo un poco." };
  if (!DATE.test(date) || Number.isNaN(Date.parse(date))) return { error: "Elige una fecha." };
  if (daysUntil(date, nowInChile().slice(0, 10)) < 0) return { error: "Esa fecha ya pasó." };
  if (time !== null && !TIME.test(time)) return { error: "Elige a qué hora suena." };

  const supabase = await createClient();
  const values = { name, target_date: date, alert_time: time };
  let result;
  if (id) {
    result = await supabase.from("countdowns").update(values).eq("id", id).select("id");
  } else {
    const { data: device } = await supabase.from("devices").select("id").limit(1).maybeSingle();
    if (!device) return { error: "No se encontró el reloj." };
    result = await supabase.from("countdowns").insert({ ...values, device_id: device.id }).select("id");
  }
  if (result.error?.code === "23514" && result.error.message.includes("máximo")) {
    return { error: "Ya hay 3 cuentas regresivas. Borra una para agregar otra." };
  }
  if (result.error) {
    console.error(result.error);
    return { error: "No se pudo guardar. Inténtalo otra vez." };
  }
  if (result.data.length === 0) return { error: "Ya no existe. Quizás la borraron desde la otra cuenta." };
  revalidatePath("/", "layout");
  redirect("/");
}

export async function deleteCountdown(id: string): Promise<SaveState> {
  const supabase = await createClient();
  const { error } = await supabase.from("countdowns").delete().eq("id", id);
  if (error) {
    console.error(error);
    return { error: "No se pudo borrar. Inténtalo otra vez." };
  }
  revalidatePath("/", "layout");
  redirect("/");
}
