import { Settings } from "lucide-react";
import Link from "next/link";
import { AutoRefresh } from "@/components/auto-refresh";
import { CountdownList } from "@/components/countdowns/countdown-list";
import { Button, buttonVariants } from "@/components/ui/button";
import { formatDateTime } from "@/lib/dates";
import { describeDay, nextOccurrence, nowInChile, REMINDER_COLUMNS, type Reminder } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { logout } from "../login/actions";

// El reloj se reporta cada 20 segundos.
const ONLINE_MS = 2 * 60 * 1000;

async function getDevice() {
  const supabase = await createClient();
  const { data, error } = await supabase.from("devices").select("last_seen").limit(1).maybeSingle();
  if (error) throw new Error("No se pudo consultar el reloj", { cause: error });
  const lastSeen: string | null = data?.last_seen ?? null;
  return { lastSeen, online: lastSeen !== null && Date.now() - Date.parse(lastSeen) < ONLINE_MS };
}

async function getNextReminder() {
  const supabase = await createClient();
  const { data, error } = await supabase.from("reminders").select(REMINDER_COLUMNS).eq("paused", false).returns<Reminder[]>();
  if (error) throw new Error("No se pudieron consultar los recordatorios", { cause: error });
  const now = nowInChile();
  const [first] = data
    .flatMap((r) => { const at = nextOccurrence(r, now); return at ? [{ at, text: r.text ?? "Alarma" }] : []; })
    .sort((a, b) => a.at.localeCompare(b.at));
  return first && { ...first, day: describeDay(first.at.slice(0, 10), now) };
}

export default async function HomePage() {
  const [profile, device, next] = await Promise.all([getProfile(), getDevice(), getNextReminder()]);
  return (
    <>
      <AutoRefresh seconds={30} />
      <header className="flex items-center justify-between gap-4">
        <h1 className="text-2xl font-semibold">Hola, {profile?.name}</h1>
        <div className="flex items-center gap-1">
          <Link href="/configuracion" aria-label="Configuración" title="Configuración"
            className={buttonVariants({ variant: "ghost", className: "size-11" })}>
            <Settings aria-hidden className="size-5" />
          </Link>
          <form action={logout}>
            <Button type="submit" variant="ghost" className="h-11 px-4">Salir</Button>
          </form>
        </div>
      </header>
      <section className="rounded-xl bg-muted p-5">
        <h2 className="text-lg font-medium">{device.online ? "El reloj está conectado" : "El reloj no está conectado"}</h2>
        {!device.online && (
          <p className="mt-1 text-muted-foreground">
            {device.lastSeen ? `Última conexión: ${formatDateTime(device.lastSeen)}` : "Todavía no se ha conectado."}
          </p>
        )}
      </section>
      <section>
        <h2 className="text-lg font-medium">Lo próximo que suena</h2>
        {next ? (
          <p className="mt-2 flex items-baseline gap-3">
            <span className="text-4xl font-semibold tabular-nums">{next.at.slice(11)}</span>
            <span className="min-w-0 break-words">{next.text}, {next.day}</span>
          </p>
        ) : (
          <p className="mt-1 text-muted-foreground">No hay nada programado.</p>
        )}
      </section>
      <CountdownList />
    </>
  );
}
