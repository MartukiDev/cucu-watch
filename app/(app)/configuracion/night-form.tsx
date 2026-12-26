"use client";

import { startTransition, useActionState, useState } from "react";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { Switch } from "@/components/ui/switch";
import { saveNight, type SettingsState } from "./actions";

export function NightForm(initial: { start: string; end: string; displayOff: boolean }) {
  const [state, action, pending] = useActionState<SettingsState, FormData>(saveNight, {});
  const [start, setStart] = useState(initial.start);
  const [end, setEnd] = useState(initial.end);
  const [displayOff, setDisplayOff] = useState(initial.displayOff);
  const changed = start !== initial.start || end !== initial.end || displayOff !== initial.displayOff;

  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        const data = new FormData(event.currentTarget);
        startTransition(() => action(data));
      }}
      className="grid gap-5"
    >
      <div>
        <h2 className="text-lg font-medium">Noche</h2>
        <p className="mt-1 text-muted-foreground">Los mensajes no suenan en este horario. Las alarmas y los recordatorios sí.</p>
      </div>
      <div className="grid grid-cols-2 gap-4">
        <div className="grid gap-2">
          <Label htmlFor="start">Empieza</Label>
          <Input id="start" name="start" type="time" required value={start} onChange={(e) => setStart(e.target.value)}
            className="h-12 text-lg tabular-nums md:text-lg" />
        </div>
        <div className="grid gap-2">
          <Label htmlFor="end">Termina</Label>
          <Input id="end" name="end" type="time" required value={end} onChange={(e) => setEnd(e.target.value)}
            className="h-12 text-lg tabular-nums md:text-lg" />
        </div>
      </div>
      <div className="flex items-center justify-between gap-6">
        <div>
          <Label htmlFor="display_off" className="text-base">Apagar la pantalla de noche</Label>
          <p id="display-help" className="text-sm text-muted-foreground">Los mensajes que lleguen se mostrarán en la mañana.</p>
        </div>
        <Switch id="display_off" name="display_off" checked={displayOff} onCheckedChange={setDisplayOff}
          aria-describedby="display-help" />
      </div>
      <Button type="submit" disabled={pending || !changed} className="h-12 text-base">
        {pending ? "Guardando…" : "Guardar horario"}
      </Button>
      <p role="status" className={`min-h-5 text-sm ${state.error ? "text-destructive" : "text-muted-foreground"}`}>
        {state.error ?? (state.saved && !changed ? "Guardado." : "")}
      </p>
    </form>
  );
}
