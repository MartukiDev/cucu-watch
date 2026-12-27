import type { Metadata } from "next";
import Link from "next/link";
import { createClient } from "@/lib/supabase/server";
import { RepliesForm } from "./replies-form";

export const metadata: Metadata = { title: "Respuestas" };

export default async function RepliesPage() {
  const supabase = await createClient();
  const { data, error } = await supabase.from("device_settings").select("replies").limit(1).maybeSingle<{ replies: string[] }>();
  if (error) throw new Error("No se pudieron cargar las respuestas", { cause: error });
  if (!data) return <p>Todavía no hay un reloj registrado.</p>;
  return (
    <>
      <div>
        <h1 className="text-2xl font-semibold">Respuestas</h1>
        <p className="mt-2 text-muted-foreground">Al leer un mensaje en el reloj, se puede contestar con una de estas.</p>
      </div>
      <RepliesForm initial={data.replies} />
      <Link href="/mensajes" className="flex h-12 items-center justify-center rounded-lg font-medium">Volver a mensajes</Link>
    </>
  );
}
