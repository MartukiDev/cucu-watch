import { Check, CheckCheck, Clock, Reply } from "lucide-react";
import type { Metadata } from "next";
import Link from "next/link";
import { AutoRefresh } from "@/components/auto-refresh";
import { formatDateTime } from "@/lib/dates";
import { getProfile } from "@/lib/session";
import { createClient } from "@/lib/supabase/server";
import { Composer } from "./composer";

export const metadata: Metadata = { title: "Mensajes" };

const PAGE_SIZE = 30;
type Message = { id: string; text: string; status: "pendiente" | "entregado"; read_at: string | null; reply: string | null; created_at: string };

const STATES = {
  pendiente: { label: "Pendiente", Icon: Clock },
  entregado: { label: "Entregado", Icon: Check },
  leido: { label: "Leído", Icon: CheckCheck },
};

function MessageState({ message }: { message: Message }) {
  const { label, Icon } = STATES[message.read_at ? "leido" : message.status];
  return (
    <p className="flex items-center gap-1.5 text-sm text-muted-foreground">
      <Icon aria-hidden className="size-4" />
      {label}, {formatDateTime(message.created_at)}
    </p>
  );
}

export default async function MessagesPage({ searchParams }: { searchParams: Promise<{ ver?: string }> }) {
  const requested = Number((await searchParams).ver);
  const limit = Number.isInteger(requested) && requested > 0 ? Math.min(requested, 990) : PAGE_SIZE;
  const supabase = await createClient();
  const [profile, { data, error }] = await Promise.all([
    getProfile(),
    supabase.from("messages").select("id, text, status, read_at, reply, created_at")
      .order("seq", { ascending: false }).limit(limit + 1).returns<Message[]>(),
  ]);
  if (error) throw new Error("No se pudieron cargar los mensajes", { cause: error });
  const messages = data.slice(0, limit);

  return (
    <>
      <AutoRefresh seconds={messages.some((m) => m.status === "pendiente") ? 5 : 30} />
      <h1 className="text-2xl font-semibold">Mensajes</h1>
      {profile?.role === "emisor" && <Composer />}
      <section aria-labelledby="historial" className="grid gap-4">
        <div className="flex items-center justify-between gap-4">
          <h2 id="historial" className="text-lg font-medium">Historial</h2>
          <Link href="/mensajes/respuestas" className="flex h-11 items-center rounded-lg px-3 font-medium text-primary">
            Editar respuestas
          </Link>
        </div>
        {messages.length === 0 && <p className="text-muted-foreground">Aún no hay mensajes.</p>}
        <ul className="divide-y">
          {messages.map((message) => (
            <li key={message.id} className="grid gap-1.5 py-4 first:pt-0">
              <p className="break-words whitespace-pre-wrap">{message.text}</p>
              {message.reply && (
                <p className="flex items-center gap-1.5 font-medium">
                  <Reply aria-hidden className="size-4 shrink-0" />
                  <span className="sr-only">Respuesta:</span>
                  <span className="min-w-0 break-words">{message.reply}</span>
                </p>
              )}
              <MessageState message={message} />
            </li>
          ))}
        </ul>
        {data.length > limit && (
          <Link href={`/mensajes?ver=${limit + PAGE_SIZE}`} scroll={false}
            className="flex h-11 items-center justify-center rounded-lg border font-medium">
            Ver más
          </Link>
        )}
      </section>
    </>
  );
}
