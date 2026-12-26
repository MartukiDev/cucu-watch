"use client";

import { useOptimistic, useState, useTransition } from "react";
import { Switch } from "@/components/ui/switch";
import { setPaused } from "./actions";

export function PauseSwitch({ id, paused, label }: { id: string; paused: boolean; label: string }) {
  const [optimistic, setOptimistic] = useOptimistic(paused);
  const [error, setError] = useState<string>();
  const [, startTransition] = useTransition();
  return (
    <div className="flex flex-col items-end gap-1">
      <Switch checked={!optimistic} aria-label={`${label}: activo`}
        onCheckedChange={(on) => startTransition(async () => {
          setOptimistic(!on);
          setError((await setPaused(id, !on)).error);
        })} />
      {error && <p role="alert" className="max-w-40 text-right text-sm text-destructive">{error}</p>}
    </div>
  );
}
