import type { Metadata } from "next";
import { NewReminder } from "@/components/reminders/reminder-pages";

export const metadata: Metadata = { title: "Nueva alarma" };

export default function Page() {
  return <NewReminder kind="alarma" />;
}
