import type { Metadata } from "next";
import { ReminderList } from "@/components/reminders/reminder-list";

export const metadata: Metadata = { title: "Recordatorios" };

export default function Page() {
  return <ReminderList kind="recordatorio" />;
}
