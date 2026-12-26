import { notFound, redirect } from "next/navigation";
import { KINDS, kindOf, type Kind } from "@/lib/kinds";
import { nowInChile, REMINDER_COLUMNS, type Reminder } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { DeleteButton } from "./delete-button";
import { ReminderForm } from "./reminder-form";

export async function NewReminder({ kind }: { kind: Kind }) {
  const profile = await getProfile();
  return (
    <>
      <h1 className="text-2xl font-semibold">{KINDS[kind].newTitle}</h1>
      <ReminderForm kind={kind} today={nowInChile().slice(0, 10)} canShare={profile?.role === "duena"} />
    </>
  );
}

export async function EditReminder({ kind, id }: { kind: Kind; id: string }) {
  const supabase = await createClient();
  const [profile, { data: reminder }] = await Promise.all([
    getProfile(),
    supabase.from("reminders").select(REMINDER_COLUMNS).eq("id", id).maybeSingle<Reminder>(),
  ]);
  if (!reminder) notFound(); // no existe, o RLS no permite verlo
  if (kindOf(reminder) !== kind) redirect(`${KINDS[kindOf(reminder)].path}/${id}`);
  const mine = reminder.created_by === profile?.id;
  return (
    <>
      <h1 className="text-2xl font-semibold">{KINDS[kind].editTitle}</h1>
      <ReminderForm kind={kind} reminder={reminder} today={nowInChile().slice(0, 10)}
        canShare={mine && profile?.role === "duena"} />
      {(mine || profile?.role === "duena") && <DeleteButton kind={kind} id={reminder.id} />}
    </>
  );
}
