"use server";

import { revalidatePath } from "next/cache";
import { createClient } from "@/lib/supabase/server";

export type SettingsState = { error?: string; saved?: number };
export type City = { name: string; latitude: number; longitude: number };

const TIME = /^([01]\d|2[0-3]):[0-5]\d$/;

async function update(values: Record<string, unknown>): Promise<SettingsState> {
  const supabase = await createClient();
  const { data, error } = await supabase.from("device_settings").update(values).not("device_id", "is", null).select("device_id");
  if (error || data.length === 0) {
    console.error(error);
    return { error: "No se pudo guardar. Inténtalo otra vez." };
  }
  revalidatePath("/configuracion");
  return { saved: Date.now() };
}

export async function saveNight(_: SettingsState, form: FormData): Promise<SettingsState> {
  const start = String(form.get("start") ?? "");
  const end = String(form.get("end") ?? "");
  if (!TIME.test(start) || !TIME.test(end)) return { error: "Elige la hora de inicio y la de término." };
  if (start === end) return { error: "El inicio y el término no pueden ser iguales." };
  return update({ night_start: start, night_end: end, night_display_off: form.get("display_off") === "on" });
}

export async function saveCity(city: City): Promise<SettingsState> {
  const name = city.name.trim().slice(0, 120);
  if (!name || !(Math.abs(city.latitude) <= 90) || !(Math.abs(city.longitude) <= 180)) {
    return { error: "Elige una ciudad de la lista." };
  }
  return update({ city_name: name, latitude: city.latitude, longitude: city.longitude });
}

export async function setDisplay(on: boolean): Promise<SettingsState> {
  const supabase = await createClient();
  const { error } = await supabase.rpc("set_display", { p_on: on });
  if (error) {
    console.error(error);
    return { error: "No se pudo cambiar la pantalla. Inténtalo otra vez." };
  }
  revalidatePath("/configuracion");
  return { saved: Date.now() };
}
