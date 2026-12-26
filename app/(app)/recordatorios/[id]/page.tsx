import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { nowInChile, REMINDER_COLUMNS, type Reminder } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { DeleteButton } from "../delete-button";
import { ReminderForm } from "../reminder-form";

export const metadata: Metadata = { title: "Editar recordatorio" };

export default async function EditReminderPage({ params }: { params: Promise<{ id: string }> }) {
  const { id } = await params;
  const supabase = await createClient();
  const [profile, { data: reminder }] = await Promise.all([
    getProfile(),
    supabase.from("reminders").select(REMINDER_COLUMNS).eq("id", id).maybeSingle<Reminder>(),
  ]);
  if (!reminder) notFound(); // no existe, o RLS no permite verlo
  const mine = reminder.created_by === profile?.id;
  return (
    <>
      <h1 className="text-2xl font-semibold">Editar recordatorio</h1>
      <ReminderForm reminder={reminder} today={nowInChile().slice(0, 10)} canShare={mine && profile?.role === "duena"} />
      {(mine || profile?.role === "duena") && <DeleteButton id={reminder.id} />}
    </>
  );
}
