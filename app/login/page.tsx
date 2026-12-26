import type { Metadata } from "next";
import { LoginForm } from "./login-form";

export const metadata: Metadata = { title: "Entrar" };

export default function LoginPage() {
  return (
    <main className="mx-auto flex w-full max-w-sm flex-1 flex-col justify-center gap-10 px-6 py-12">
      <h1 className="text-5xl font-semibold tracking-tight">Cucú</h1>
      <LoginForm />
    </main>
  );
}
