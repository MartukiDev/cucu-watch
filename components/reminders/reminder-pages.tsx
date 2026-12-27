import { notFound, redirect } from "next/navigation";
import { DeleteButton } from "@/components/delete-button";
import { KINDS, kindOf, type Kind } from "@/lib/kinds";
import { getMelodies } from "@/lib/melodies-query";
import { nowInChile, REMINDER_COLUMNS, type Reminder } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { deleteReminder } from "./actions";
import { ReminderForm } from "./reminder-form";

export async function NewReminder({ kind }: { kind: Kind }) {
  const [profile, melodies] = await Promise.all([getProfile(), getMelodies()]);
  return (
    <>
      <h1 className="text-2xl font-semibold">{KINDS[kind].newTitle}</h1>
      <ReminderForm kind={kind} today={nowInChile().slice(0, 10)} canShare={profile?.role === "duena"} melodies={melodies} />
    </>
  );
}

export async function EditReminder({ kind, id }: { kind: Kind; id: string }) {
  const supabase = await createClient();
  const [profile, { data: reminder }, melodies] = await Promise.all([
    getProfile(),
    supabase.from("reminders").select(REMINDER_COLUMNS).eq("id", id).maybeSingle<Reminder>(),
    getMelodies(),
  ]);
  if (!reminder) notFound(); // no existe, o RLS no permite verlo
  if (kindOf(reminder) !== kind) redirect(`${KINDS[kindOf(reminder)].path}/${id}`);
  const mine = reminder.created_by === profile?.id;
  return (
    <>
      <h1 className="text-2xl font-semibold">{KINDS[kind].editTitle}</h1>
      <ReminderForm kind={kind} reminder={reminder} today={nowInChile().slice(0, 10)}
        canShare={mine && profile?.role === "duena"} melodies={melodies} />
      {(mine || profile?.role === "duena") && (
        <DeleteButton label={KINDS[kind].delete} title={KINDS[kind].confirm}
          description="Dejará de sonar en el reloj y no se puede recuperar." action={deleteReminder.bind(null, kind, reminder.id)} />
      )}
    </>
  );
}
