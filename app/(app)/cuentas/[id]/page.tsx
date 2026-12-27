import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { deleteCountdown } from "@/components/countdowns/actions";
import { CountdownForm } from "@/components/countdowns/countdown-form";
import { DeleteButton } from "@/components/delete-button";
import { COUNTDOWN_COLUMNS, type Countdown } from "@/lib/countdown";
import { nowInChile } from "@/lib/reminders";
import { createClient } from "@/lib/supabase/server";

export const metadata: Metadata = { title: "Editar cuenta regresiva" };

export default async function Page({ params }: { params: Promise<{ id: string }> }) {
  const supabase = await createClient();
  const { data } = await supabase.from("countdowns").select(COUNTDOWN_COLUMNS).eq("id", (await params).id)
    .maybeSingle<Countdown>();
  if (!data) notFound();
  return (
    <>
      <h1 className="text-2xl font-semibold">Editar cuenta regresiva</h1>
      <CountdownForm countdown={data} today={nowInChile().slice(0, 10)} />
      <DeleteButton label="Borrar cuenta regresiva" title="¿Borrar esta cuenta regresiva?"
        description="Dejará de verse en el reloj y en las dos cuentas." action={deleteCountdown.bind(null, data.id)} />
    </>
  );
}
