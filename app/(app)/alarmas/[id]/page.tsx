import type { Metadata } from "next";
import { EditReminder } from "@/components/reminders/reminder-pages";

export const metadata: Metadata = { title: "Editar alarma" };

export default async function Page({ params }: { params: Promise<{ id: string }> }) {
  return <EditReminder kind="alarma" id={(await params).id} />;
}
