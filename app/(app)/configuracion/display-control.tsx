"use client";

import { useState, useTransition } from "react";
import { Button } from "@/components/ui/button";
import { setDisplay } from "./actions";

export function DisplayControl({ dark, byNight }: { dark: boolean; byNight: boolean }) {
  const [pending, startTransition] = useTransition();
  const [error, setError] = useState<string>();
  return (
    <section className="grid gap-4 rounded-xl bg-muted p-5">
      <div>
        <h2 className="text-lg font-medium">{dark ? "La pantalla está apagada" : "La pantalla está encendida"}</h2>
        <p className="mt-1 text-muted-foreground">
          {!dark
            ? "Las alarmas y los mensajes se ven al llegar."
            : byNight
              ? "Se apagó por el horario nocturno. Si la enciendes, queda así hasta que termine la noche."
              : "Se enciende sola un momento cuando suena una alarma o llega un mensaje de día."}
        </p>
      </div>
      <Button type="button" disabled={pending} className="h-12 text-base"
        onClick={() => startTransition(async () => setError((await setDisplay(dark)).error))}>
        {pending ? "Cambiando…" : dark ? "Encender ahora" : "Apagar ahora"}
      </Button>
      {error && <p role="alert" className="text-sm text-destructive">{error}</p>}
    </section>
  );
}
