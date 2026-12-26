import Link from "next/link";
import { buttonVariants } from "@/components/ui/button";
import { describeDay, describeRepeat, nextOccurrence, nowInChile, REMINDER_COLUMNS, type Reminder } from "@/lib/reminders";
import { KINDS, kindOf, type Kind } from "@/lib/kinds";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { PauseSwitch } from "./pause-switch";

const KIND_SHARED = { alarma: "compartida", recordatorio: "compartido" };
const KIND_PRIVATE = { alarma: "privada", recordatorio: "privado" };

export async function ReminderList({ kind }: { kind: Kind }) {
  const copy = KINDS[kind];
  const supabase = await createClient();
  const [profile, reminders, profiles] = await Promise.all([
    getProfile(),
    supabase.from("reminders").select(REMINDER_COLUMNS).returns<Reminder[]>(),
    supabase.from("profiles").select("id, name"),
  ]);
  if (reminders.error) throw new Error("No se pudieron cargar los recordatorios", { cause: reminders.error });
  const names = new Map(profiles.data?.map((p) => [p.id, p.name]));
  const now = nowInChile();
  // Primero lo que viene; al final, lo pausado y lo que ya pasó.
  const items = reminders.data
    .filter((reminder) => kindOf(reminder) === kind)
    .map((reminder) => ({ reminder, next: nextOccurrence(reminder, now) }))
    .sort((a, b) => (a.next ?? `9${a.reminder.local_date}`).localeCompare(b.next ?? `9${b.reminder.local_date}`));

  return (
    <>
      <header className="flex items-center justify-between gap-4">
        <h1 className="text-2xl font-semibold">{copy.title}</h1>
        <Link href={copy.newPath} className={buttonVariants({ className: "h-11 px-5 text-base" })}>{copy.add}</Link>
      </header>
      {items.length === 0 && <p className="text-muted-foreground">{copy.empty}</p>}
      <ul className="divide-y">
        {items.map(({ reminder: r, next }) => {
          const label = r.text ?? `Alarma de las ${r.local_time.slice(0, 5)}`;
          const mine = r.created_by === profile?.id;
          const details = [
            describeRepeat(r),
            !mine && `de ${names.get(r.created_by)}`,
            mine && profile?.role === "duena" && (r.shared ? KIND_SHARED[kind] : KIND_PRIVATE[kind]),
          ].filter(Boolean).join(", ");
          return (
            <li key={r.id} className="flex items-center gap-4 py-4 first:pt-0">
              <Link href={`${copy.path}/${r.id}`} className={`min-w-0 flex-1 rounded-lg outline-none focus-visible:ring-3 focus-visible:ring-ring/50 ${next ? "" : "text-muted-foreground"}`}>
                <span className="flex items-baseline gap-3">
                  <span className="text-3xl font-semibold tabular-nums">{r.local_time.slice(0, 5)}</span>
                  {r.text && <span className="min-w-0 text-lg break-words">{r.text}</span>}
                </span>
                <span className="mt-1 block text-sm text-muted-foreground">{details}</span>
                {next && r.repeat !== "una_vez" && (
                  <span className="block text-sm text-muted-foreground">Próxima vez: {describeDay(next.slice(0, 10), now)}</span>
                )}
                {!next && <span className="block text-sm">{r.paused ? "Pausado" : copy.past}</span>}
              </Link>
              {(next || r.paused) && <PauseSwitch id={r.id} paused={r.paused} label={label} />}
            </li>
          );
        })}
      </ul>
    </>
  );
}
