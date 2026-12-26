import type { Metadata } from "next";
import Image from "next/image";
import { LoginForm } from "./login-form";
import logo from "./logo.png";

export const metadata: Metadata = { title: "Entrar" };

export default function LoginPage() {
  return (
    <main className="mx-auto flex w-full max-w-sm flex-1 flex-col justify-center gap-10 px-6 py-12">
      <h1>
        <Image src={logo} alt="Cucú" sizes="240px" preload className="mx-auto h-auto w-60" />
      </h1>
      <LoginForm />
    </main>
  );
}
