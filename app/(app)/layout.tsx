import { AlarmBanner } from "@/components/alarm-banner";
import { Nav } from "@/components/nav";
import { Button } from "@/components/ui/button";
import { getProfile } from "@/lib/session";
import { logout } from "../login/actions";

export default async function AppLayout({ children }: { children: React.ReactNode }) {
  const profile = await getProfile();
  if (!profile) {
    return (
      <main className="mx-auto grid w-full max-w-sm flex-1 content-center gap-6 px-6">
        <h1 className="text-2xl font-semibold">Cuenta sin acceso</h1>
        <p>Esta cuenta existe, pero no tiene un perfil en Cucú.</p>
        <form action={logout}>
          <Button type="submit" className="h-12 px-5 text-base">Salir</Button>
        </form>
      </main>
    );
  }
  return (
    <>
      <main className="mx-auto flex w-full max-w-lg flex-1 flex-col gap-8 px-5 pt-8 pb-28">
        <AlarmBanner />
        {children}
      </main>
      <Nav />
    </>
  );
}
