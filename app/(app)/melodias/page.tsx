import type { Metadata } from "next";
import Link from "next/link";
import { MessageMelody } from "@/components/melodies/message-melody";
import { PlayButton } from "@/components/melodies/play-button";
import { buttonVariants } from "@/components/ui/button";
import { getMelodies } from "@/lib/melodies-query";
import { MELODIES_MAX } from "@/lib/melody";
import { createClient } from "@/lib/supabase/server";

export const metadata: Metadata = { title: "Melodías" };

export default async function MelodiesPage() {
  const supabase = await createClient();
  const [melodies, settings] = await Promise.all([
    getMelodies(),
    supabase.from("device_settings").select("message_melody").limit(1).maybeSingle<{ message_melody: string | null }>(),
  ]);
  if (settings.error) throw new Error("No se pudo cargar la configuración", { cause: settings.error });
  return (
    <>
      <header className="flex items-center justify-between gap-4">
        <h1 className="text-2xl font-semibold">Melodías</h1>
        {melodies.length < MELODIES_MAX && (
          <Link href="/melodias/nueva" className={buttonVariants({ className: "h-11 px-5 text-base" })}>Nueva</Link>
        )}
      </header>
      <MessageMelody melodies={melodies} current={settings.data?.message_melody ?? ""} />
      <section aria-labelledby="guardadas">
        <h2 id="guardadas" className="text-lg font-medium">Guardadas <span className="text-sm font-normal text-muted-foreground tabular-nums">{melodies.length}/{MELODIES_MAX}</span></h2>
        {melodies.length === 0 && <p className="mt-1 text-muted-foreground">Compón una o pega un código RTTTL.</p>}
        <ul className="divide-y">
          {melodies.map((m) => (
            <li key={m.id} className="flex items-center gap-4 py-3">
              <Link href={`/melodias/${m.id}`} className="flex min-h-12 min-w-0 flex-1 items-center break-words">{m.name}</Link>
              <PlayButton notes={m.notes} name={m.name} />
            </li>
          ))}
        </ul>
      </section>
      <Link href="/configuracion" className="flex h-12 items-center justify-center rounded-lg font-medium">Volver a configuración</Link>
    </>
  );
}
