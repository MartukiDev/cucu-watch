import type { Metadata } from "next";
import { CountdownForm } from "@/components/countdowns/countdown-form";
import { nowInChile } from "@/lib/reminders";

export const metadata: Metadata = { title: "Nueva cuenta regresiva" };

export default function Page() {
  return (
    <>
      <h1 className="text-2xl font-semibold">Nueva cuenta regresiva</h1>
      <CountdownForm today={nowInChile().slice(0, 10)} />
    </>
  );
}
