import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { DeleteButton } from "@/components/delete-button";
import { deleteMelody } from "@/components/melodies/actions";
import { MelodyForm } from "@/components/melodies/melody-form";
import { MELODY_COLUMNS, type Melody } from "@/lib/melody";
import { createClient } from "@/lib/supabase/server";

export const metadata: Metadata = { title: "Editar melodía" };

export default async function Page({ params }: { params: Promise<{ id: string }> }) {
  const supabase = await createClient();
  const { data } = await supabase.from("melodies").select(MELODY_COLUMNS).eq("id", (await params).id).maybeSingle<Melody>();
  if (!data) notFound();
  return (
    <>
      <h1 className="text-2xl font-semibold">Editar melodía</h1>
      <MelodyForm melody={data} />
      <DeleteButton label="Borrar melodía" title="¿Borrar esta melodía?"
        description="Lo que la use volverá a sonar con la melodía original del reloj." action={deleteMelody.bind(null, data.id)} />
    </>
  );
}
