import { Button } from "@/components/ui/button";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { logout } from "../login/actions";

const lastSeenFormat = new Intl.DateTimeFormat("es-CL", {
  dateStyle: "medium",
  timeStyle: "short",
  timeZone: "America/Santiago",
});

export default async function HomePage() {
  const profile = await getProfile();
  const supabase = await createClient();
  const { data: device } = profile
    ? await supabase.from("devices").select("name, last_seen").limit(1).maybeSingle()
    : { data: null };

  return (
    <main className="mx-auto flex w-full max-w-lg flex-1 flex-col gap-8 px-5 py-8">
      <header className="flex items-center justify-between gap-4">
        <h1 className="text-2xl font-semibold">
          {profile ? `Hola, ${profile.name}` : "Cuenta sin acceso"}
        </h1>
        <form action={logout}>
          <Button type="submit" variant="ghost" className="h-11 px-4">Salir</Button>
        </form>
      </header>
      {profile ? (
        <section className="rounded-xl bg-muted p-5">
          <h2 className="font-medium">Reloj</h2>
          <p className="mt-1 text-muted-foreground">
            {device?.last_seen
              ? `Última conexión: ${lastSeenFormat.format(new Date(device.last_seen))}`
              : "Todavía no se ha conectado."}
          </p>
        </section>
      ) : (
        <p>Esta cuenta existe, pero no tiene un perfil en Cucú.</p>
      )}
    </main>
  );
}
