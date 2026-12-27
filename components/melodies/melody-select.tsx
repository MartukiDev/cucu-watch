"use client";

import type { Melody } from "@/lib/melody";
import { PlayButton } from "./play-button";

type Props = {
  id: string; name?: string; melodies: Melody[]; value: string; disabled?: boolean; onChange: (id: string) => void;
};

/** "" es la original del reloj, que no se puede escuchar aquí. */
export function MelodySelect({ id, name, melodies, value, disabled, onChange }: Props) {
  const chosen = melodies.find((m) => m.id === value);
  return (
    <div className="flex items-center gap-2">
      <select id={id} name={name} value={chosen ? value : ""} disabled={disabled} onChange={(e) => onChange(e.target.value)}
        className="h-12 w-full min-w-0 rounded-lg border border-input bg-background px-2.5 text-base outline-none focus-visible:border-ring focus-visible:ring-3 focus-visible:ring-ring/50 disabled:opacity-50">
        <option value="">Original del reloj</option>
        {melodies.map((m) => <option key={m.id} value={m.id}>{m.name}</option>)}
      </select>
      {chosen && <PlayButton key={chosen.id} notes={chosen.notes} name={chosen.name} />}
    </div>
  );
}
