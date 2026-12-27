import Link from "next/link";
import { COUNTDOWN_COLUMNS, COUNTDOWN_MAX, daysUntil, describeDays, type Countdown } from "@/lib/countdown";
import { nowInChile } from "@/lib/reminders";
import { createClient } from "@/lib/supabase/server";

export async function CountdownList() {
  const today = nowInChile().slice(0, 10);
  const supabase = await createClient();
  const { data, error } = await supabase.from("countdowns").select(COUNTDOWN_COLUMNS)
    .gte("target_date", today).order("target_date").order("created_at").returns<Countdown[]>();
  if (error) throw new Error("No se pudieron cargar las cuentas regresivas", { cause: error });
  return (
    <section aria-labelledby="cuentas">
      <div className="flex items-center justify-between gap-4">
        <h2 id="cuentas" className="text-lg font-medium">Cuenta regresiva</h2>
        {data.length < COUNTDOWN_MAX && (
          <Link href="/cuentas/nueva" className="flex h-11 items-center rounded-lg px-3 font-medium text-primary">Agregar</Link>
        )}
      </div>
      {data.length === 0 ? (
        <p className="mt-1 text-muted-foreground">Agrega una fecha y el reloj mostrará cuántos días faltan.</p>
      ) : (
        <ul className="divide-y">
          {data.map((c) => (
            <li key={c.id}>
              <Link href={`/cuentas/${c.id}`} className="flex min-h-14 items-center justify-between gap-4 py-3">
                <span className="min-w-0 break-words">{c.name}</span>
                <span className="shrink-0 font-medium tabular-nums">{describeDays(daysUntil(c.target_date, today))}</span>
              </Link>
            </li>
          ))}
        </ul>
      )}
    </section>
  );
}
