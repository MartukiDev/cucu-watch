"use client";

import Link from "next/link";
import { startTransition, useActionState, useState } from "react";
import { LcdPreview } from "@/components/lcd-preview";
import { MelodySelect } from "@/components/melodies/melody-select";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { Switch } from "@/components/ui/switch";
import { KINDS, type Kind } from "@/lib/kinds";
import type { Melody } from "@/lib/melody";
import { REMINDER_MAX, WEEKDAYS, type Reminder, type Repeat } from "@/lib/reminders";
import { saveReminder, type SaveState } from "./actions";

const REPEAT_OPTIONS: { value: Repeat; label: string }[] = [
  { value: "una_vez", label: "Una sola vez" },
  { value: "diaria", label: "Todos los días" },
  { value: "semanal", label: "Ciertos días" },
  { value: "anual", label: "Cada año" },
];
const option =
  "flex h-12 cursor-pointer items-center justify-center rounded-lg border text-base has-checked:border-primary has-checked:bg-primary has-checked:text-primary-foreground has-focus-visible:ring-3 has-focus-visible:ring-ring/50";

type Props = { kind: Kind; reminder?: Reminder; today: string; canShare: boolean; melodies: Melody[] };

export function ReminderForm({ kind, reminder, today, canShare, melodies }: Props) {
  const [state, action, pending] = useActionState<SaveState, FormData>(saveReminder.bind(null, kind, reminder?.id ?? null), {});
  // Controlados, para que un error no borre lo escrito.
  const [text, setText] = useState(reminder?.text ?? "");
  const [time, setTime] = useState(reminder?.local_time.slice(0, 5) ?? "");
  const [date, setDate] = useState(reminder?.local_date ?? today);
  const [repeat, setRepeat] = useState<Repeat>(reminder?.repeat ?? "una_vez");
  const [weekdays, setWeekdays] = useState(reminder?.weekdays ?? 0);
  const [melody, setMelody] = useState(reminder?.melody_id ?? "");
  const [shared, setShared] = useState(reminder?.shared ?? false);

  return (
    // Con `action`, React reinicia el formulario al terminar y desmarca la repetición elegida.
    <form
      onSubmit={(event) => {
        event.preventDefault();
        const data = new FormData(event.currentTarget);
        startTransition(() => action(data));
      }}
      className="grid gap-7"
    >
      {kind === "recordatorio" && (
        <div className="grid gap-2">
          <div className="mb-3"><LcdPreview text={text} reminderTime={time || "--:--"} /></div>
          <Label htmlFor="text">Qué recordar</Label>
          <Input id="text" name="text" required value={text} onChange={(e) => setText(e.target.value)}
            maxLength={REMINDER_MAX} autoComplete="off" className="h-12 text-base md:text-base" />
        </div>
      )}

      <div className="grid gap-2">
        <Label htmlFor="time">Hora</Label>
        <Input id="time" name="time" type="time" required value={time} onChange={(e) => setTime(e.target.value)}
          className="h-14 w-52 text-2xl tabular-nums md:text-2xl" />
      </div>

      <fieldset className="grid gap-2">
        <legend className="mb-2 text-sm font-medium">Repetición</legend>
        <div className="grid grid-cols-2 gap-2">
          {REPEAT_OPTIONS.map(({ value, label }) => (
            <label key={value} className={option}>
              <input type="radio" name="repeat" value={value} checked={repeat === value}
                onChange={() => setRepeat(value)} className="sr-only" />
              {label}
            </label>
          ))}
        </div>
      </fieldset>

      {(repeat === "una_vez" || repeat === "anual") && (
        <div className="grid gap-2">
          <Label htmlFor="date">{repeat === "anual" ? "Fecha que se repite" : "Fecha"}</Label>
          <Input id="date" name="date" type="date" required min={repeat === "una_vez" ? today : undefined} value={date}
            onChange={(e) => setDate(e.target.value)} className="h-12 w-52 text-base md:text-base" />
        </div>
      )}
      {repeat === "semanal" && (
        <fieldset>
          <legend className="mb-2 text-sm font-medium">Días</legend>
          <div className="grid grid-cols-7 gap-1.5">
            {WEEKDAYS.map((name, i) => (
              <label key={name} className={option}>
                <input type="checkbox" name="weekday" value={i} checked={Boolean(weekdays & (1 << i))}
                  onChange={() => setWeekdays((mask) => mask ^ (1 << i))} aria-label={name} className="sr-only" />
                <span aria-hidden>{["L", "M", "X", "J", "V", "S", "D"][i]}</span>
              </label>
            ))}
          </div>
        </fieldset>
      )}

      <div className="grid gap-2">
        <Label htmlFor="melody">Melodía</Label>
        <MelodySelect id="melody" name="melody" melodies={melodies} value={melody} onChange={setMelody} />
      </div>

      {canShare && (
        <div className="flex items-center justify-between gap-6">
          <input type="hidden" name="privacy" value="1" />
          <div>
            <Label htmlFor="shared" className="text-base">Compartir</Label>
            <p id="shared-help" className="text-sm text-muted-foreground">
              {shared ? "También se puede ver y editar desde la otra cuenta." : kind === "alarma" ? "Solo tú puedes verla." : "Solo tú puedes verlo."}
            </p>
          </div>
          <Switch id="shared" name="shared" checked={shared} onCheckedChange={setShared} aria-describedby="shared-help" />
        </div>
      )}

      <div className="grid gap-3">
        <p role="alert" className="min-h-5 text-sm text-destructive">{state.error}</p>
        <Button type="submit" disabled={pending} className="h-12 text-base">{pending ? "Guardando…" : "Guardar"}</Button>
        <Link href={KINDS[kind].path} className="flex h-12 items-center justify-center rounded-lg font-medium">Cancelar</Link>
      </div>
    </form>
  );
}
