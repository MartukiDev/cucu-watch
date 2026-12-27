import { ChevronRight } from "lucide-react";
import type { Metadata } from "next";
import Link from "next/link";
import { AutoRefresh } from "@/components/auto-refresh";
import { isDark, type DisplaySettings } from "@/lib/night";
import { nowInChile } from "@/lib/reminders";
import { createClient } from "@/lib/supabase/server";
import { CityPicker } from "./city-picker";
import { DisplayControl } from "./display-control";
import { NightForm } from "./night-form";

export const metadata: Metadata = { title: "Configuración" };

type Settings = DisplaySettings & { city_name: string };

export default async function SettingsPage() {
  const supabase = await createClient();
  const { data, error } = await supabase.from("device_settings")
    .select("city_name, night_start, night_end, night_display_off, display_on, display_on_at").limit(1).maybeSingle<Settings>();
  if (error) throw new Error("No se pudo cargar la configuración", { cause: error });
  if (!data) return <p>Todavía no hay un reloj registrado.</p>;

  const now = new Date();
  const dark = isDark(data, now, nowInChile(now).slice(11));
  const start = data.night_start.slice(0, 5);
  const end = data.night_end.slice(0, 5);
  return (
    <>
      <AutoRefresh seconds={30} />
      <h1 className="text-2xl font-semibold">Configuración</h1>
      <DisplayControl dark={dark} byNight={dark && data.display_on} />
      <NightForm start={start} end={end} displayOff={data.night_display_off} />
      <Link href="/melodias" className="flex min-h-14 items-center justify-between gap-4 rounded-xl border px-5 py-3">
        <span>
          <span className="block text-lg font-medium">Melodías</span>
          <span className="block text-muted-foreground">Compón, pega o elige lo que suena en el reloj.</span>
        </span>
        <ChevronRight aria-hidden className="size-5 shrink-0" />
      </Link>
      <CityPicker current={data.city_name} />
    </>
  );
}
