import type { Metadata } from "next";
import { nowInChile } from "@/lib/reminders";
import { getProfile } from "@/lib/session";
import { ReminderForm } from "../reminder-form";

export const metadata: Metadata = { title: "Nuevo recordatorio" };

export default async function NewReminderPage() {
  const profile = await getProfile();
  return (
    <>
      <h1 className="text-2xl font-semibold">Nuevo recordatorio</h1>
      <ReminderForm today={nowInChile().slice(0, 10)} canShare={profile?.role === "duena"} />
    </>
  );
}
