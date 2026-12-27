import type { Metadata } from "next";
import { MelodyForm } from "@/components/melodies/melody-form";

export const metadata: Metadata = { title: "Nueva melodía" };

export default function Page() {
  return (
    <>
      <h1 className="text-2xl font-semibold">Nueva melodía</h1>
      <MelodyForm />
    </>
  );
}
