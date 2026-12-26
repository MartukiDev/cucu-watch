import Link from "next/link";

export default function NotFound() {
  return (
    <main className="mx-auto grid w-full max-w-sm flex-1 content-center gap-4 px-6">
      <h1 className="text-2xl font-semibold">Esto no está aquí</h1>
      <p>Puede que lo hayan borrado o que ya no esté compartido.</p>
      <Link href="/" className="font-medium text-primary underline underline-offset-4">Volver al inicio</Link>
    </main>
  );
}
