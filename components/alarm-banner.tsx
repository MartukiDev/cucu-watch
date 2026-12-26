"use client";

import { useEffect, useState } from "react";
import { Button } from "@/components/ui/button";
import { createClient } from "@/lib/supabase/client";

type Alarm = { id: string; text_visible: boolean; text: string | null; stop_requested: boolean };
const CHECK_MS = 3000; // una alarma dura solo 30 segundos

/** Si el reloj está sonando, permite apagarlo desde cualquier página. */
export function AlarmBanner() {
  const [supabase] = useState(createClient);
  const [alarm, setAlarm] = useState<Alarm | null>(null);
  const [stopping, setStopping] = useState<string | null>(null);
  const [failed, setFailed] = useState(false);

  useEffect(() => {
    let active = true;
    const check = async () => {
      if (document.visibilityState !== "visible") return;
      const { data, error } = await supabase.rpc("current_alarm");
      if (active && !error) setAlarm((data as Alarm[])[0] ?? null);
    };
    void check();
    const timer = setInterval(check, CHECK_MS);
    document.addEventListener("visibilitychange", check);
    return () => {
      active = false;
      clearInterval(timer);
      document.removeEventListener("visibilitychange", check);
    };
  }, [supabase]);

  if (!alarm) return null;
  const waiting = alarm.stop_requested || stopping === alarm.id;

  async function stop(id: string) {
    setStopping(id);
    setFailed(false);
    const { error } = await supabase.rpc("stop_alarm", { alarm_id: id });
    if (error) {
      setStopping(null);
      setFailed(true);
    }
  }

  return (
    <section role="alert" className="grid gap-4 rounded-xl bg-primary p-5 text-primary-foreground">
      <div>
        <h2 className="text-xl font-semibold">Alarma sonando</h2>
        {alarm.text_visible && alarm.text && <p className="mt-1 text-lg break-words">{alarm.text}</p>}
        {failed && <p className="mt-1">No se pudo apagar. Inténtalo otra vez.</p>}
      </div>
      <Button type="button" variant="secondary" disabled={waiting} onClick={() => stop(alarm.id)}
        className="h-16 text-xl font-semibold">
        {waiting ? "Apagando…" : "Apagar"}
      </Button>
    </section>
  );
}
