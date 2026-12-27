"use client";

import { useOptimistic, useState, useTransition } from "react";
import { Label } from "@/components/ui/label";
import type { Melody } from "@/lib/melody";
import { setMessageMelody, type SaveState } from "./actions";
import { MelodySelect } from "./melody-select";

export function MessageMelody({ melodies, current }: { melodies: Melody[]; current: string }) {
  const [value, setValue] = useOptimistic(current);
  const [state, setState] = useState<SaveState>({});
  const [pending, startTransition] = useTransition();
  return (
    <section className="grid gap-2">
      <Label htmlFor="message-melody" className="text-base">Cuando llega un mensaje</Label>
      <MelodySelect id="message-melody" melodies={melodies} value={value} disabled={pending}
        onChange={(id) => startTransition(async () => {
          setValue(id);
          setState(await setMessageMelody(id));
        })} />
      <p role="status" className={`min-h-5 text-sm ${state.error ? "text-destructive" : "text-muted-foreground"}`}>
        {state.error ?? (state.saved && !pending ? "Guardado." : "La de cada alarma se elige al crearla o editarla.")}
      </p>
    </section>
  );
}
