"use client";

import Link from "next/link";
import { startTransition, useActionState, useState } from "react";
import { LcdScreen } from "@/components/lcd-screen";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { Switch } from "@/components/ui/switch";
import { countdownRows, NAME_MAX, NAME_ROWS, nameLines, type Countdown } from "@/lib/countdown";
import { saveCountdown, type SaveState } from "./actions";

export function CountdownForm({ countdown, today }: { countdown?: Countdown; today: string }) {
  const [state, action, pending] = useActionState<SaveState, FormData>(saveCountdown.bind(null, countdown?.id ?? null), {});
  const [name, setName] = useState(countdown?.name ?? "");
  const [date, setDate] = useState(countdown?.target_date ?? "");
  const [alert, setAlert] = useState(countdown ? countdown.alert_time !== null : true);
  const [time, setTime] = useState(countdown?.alert_time?.slice(0, 5) ?? "09:00");
  const tooLong = nameLines(name).length > NAME_ROWS;
  const rows = countdownRows(name, date, today);

  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        const data = new FormData(event.currentTarget);
        startTransition(() => action(data));
      }}
      className="grid gap-7"
    >
      <LcdScreen rows={rows} label={`Vista previa: ${rows.map((row) => row.trim()).filter(Boolean).join(", ") || "vacía"}`} />
      <div className="grid gap-2">
        <Label htmlFor="name">Qué esperan</Label>
        <Input id="name" name="name" required value={name} onChange={(e) => setName(e.target.value)}
          maxLength={NAME_MAX} autoComplete="off" aria-invalid={tooLong || undefined} aria-describedby="name-help"
          className="h-12 text-base md:text-base" />
        <p id="name-help" className={`text-sm ${tooLong ? "text-destructive" : "text-muted-foreground"}`}>
          {tooLong ? "No cabe en dos filas del reloj. Acórtalo un poco." : "Hasta dos filas del reloj."}
        </p>
      </div>
      <div className="grid gap-2">
        <Label htmlFor="date">Fecha</Label>
        <Input id="date" name="date" type="date" required min={today} value={date}
          onChange={(e) => setDate(e.target.value)} className="h-12 w-52 text-base md:text-base" />
      </div>
      <div className="grid gap-4">
        <div className="flex items-center justify-between gap-6">
          <div>
            <Label htmlFor="alert" className="text-base">Sonar ese día</Label>
            <p id="alert-help" className="text-sm text-muted-foreground">
              {alert ? "El reloj toca una melodía especial y muestra que llegó el día." : "Solo se verá en la pantalla."}
            </p>
          </div>
          <Switch id="alert" name="alert" checked={alert} onCheckedChange={setAlert} aria-describedby="alert-help" />
        </div>
        {alert && (
          <div className="grid gap-2">
            <Label htmlFor="time">Hora</Label>
            <Input id="time" name="time" type="time" required value={time} onChange={(e) => setTime(e.target.value)}
              className="h-12 w-52 text-base tabular-nums md:text-base" />
          </div>
        )}
      </div>
      <div className="grid gap-3">
        <p role="alert" className="min-h-5 text-sm text-destructive">{state.error}</p>
        <Button type="submit" disabled={pending || tooLong} className="h-12 text-base">{pending ? "Guardando…" : "Guardar"}</Button>
        <Link href="/" className="flex h-12 items-center justify-center rounded-lg font-medium">Cancelar</Link>
      </div>
    </form>
  );
}
