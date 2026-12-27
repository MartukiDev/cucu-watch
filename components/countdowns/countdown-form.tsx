"use client";

import Link from "next/link";
import { startTransition, useActionState, useState } from "react";
import { LcdScreen } from "@/components/lcd-screen";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { countdownRows, type Countdown } from "@/lib/countdown";
import { LCD_COLS } from "@/lib/lcd";
import { saveCountdown, type SaveState } from "./actions";

export function CountdownForm({ countdown, today }: { countdown?: Countdown; today: string }) {
  const [state, action, pending] = useActionState<SaveState, FormData>(saveCountdown.bind(null, countdown?.id ?? null), {});
  const [name, setName] = useState(countdown?.name ?? "");
  const [date, setDate] = useState(countdown?.target_date ?? "");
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
          maxLength={LCD_COLS} autoComplete="off" className="h-12 text-base md:text-base" />
      </div>
      <div className="grid gap-2">
        <Label htmlFor="date">Fecha</Label>
        <Input id="date" name="date" type="date" required min={today} value={date}
          onChange={(e) => setDate(e.target.value)} className="h-12 w-52 text-base md:text-base" />
      </div>
      <div className="grid gap-3">
        <p role="alert" className="min-h-5 text-sm text-destructive">{state.error}</p>
        <Button type="submit" disabled={pending} className="h-12 text-base">{pending ? "Guardando…" : "Guardar"}</Button>
        <Link href="/" className="flex h-12 items-center justify-center rounded-lg font-medium">Cancelar</Link>
      </div>
    </form>
  );
}
