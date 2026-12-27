"use client";

import { Plus, X } from "lucide-react";
import { useRef, useState, useTransition } from "react";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { REPLIES_MAX, REPLY_MAX, replyError, replyLength } from "@/lib/replies";
import { saveReplies } from "./actions";

type Item = { key: number; text: string };
const toItems = (replies: string[]): Item[] => replies.map((text, key) => ({ key, text }));

export function RepliesForm({ initial }: { initial: string[] }) {
  const [items, setItems] = useState(() => toItems(initial));
  const [saved, setSaved] = useState(initial);
  const [message, setMessage] = useState<{ error?: string; done?: boolean }>({});
  const [pending, startTransition] = useTransition();
  const nextKey = useRef(initial.length);
  const texts = items.map((item) => item.text);
  const changed = JSON.stringify(texts) !== JSON.stringify(saved);
  const invalid = texts.some((text) => text.trim() && replyError(text));

  const edit = (next: Item[]) => {
    setItems(next);
    setMessage({});
  };

  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        startTransition(async () => {
          const result = await saveReplies(texts);
          if (result.saved) {
            setSaved(result.saved);
            setItems(toItems(result.saved));
            nextKey.current = result.saved.length;
          }
          setMessage({ error: result.error, done: Boolean(result.saved) });
        });
      }}
      className="grid gap-5"
    >
      {items.length === 0 && (
        <p className="text-muted-foreground">Sin respuestas, el reloj solo marca los mensajes como leídos.</p>
      )}
      <ol className="grid gap-4">
        {items.map(({ key, text }, i) => {
          const error = text.trim() ? replyError(text) : undefined;
          return (
            <li key={key} className="grid gap-1">
              <div className="flex items-center gap-2">
                <Input value={text} readOnly={pending} autoComplete="off" aria-label={`Respuesta ${i + 1}`}
                  aria-invalid={error ? true : undefined} aria-describedby={`reply-${key}`}
                  onChange={(e) => edit(items.map((item) => (item.key === key ? { key, text: e.target.value } : item)))}
                  className="h-12 text-base md:text-base" />
                <Button type="button" variant="ghost" disabled={pending} aria-label={`Quitar respuesta ${i + 1}`}
                  onClick={() => edit(items.filter((item) => item.key !== key))} className="size-12 shrink-0">
                  <X aria-hidden className="size-5" />
                </Button>
              </div>
              <p id={`reply-${key}`} className={`text-sm tabular-nums ${error ? "text-destructive" : "text-muted-foreground"}`}>
                {error ?? `${replyLength(text)}/${REPLY_MAX}`}
              </p>
            </li>
          );
        })}
      </ol>
      {items.length < REPLIES_MAX && (
        <Button type="button" variant="outline" disabled={pending} className="h-12 text-base"
          onClick={() => edit([...items, { key: nextKey.current++, text: "" }])}>
          <Plus aria-hidden className="size-5" /> Agregar respuesta
        </Button>
      )}
      <Button type="submit" disabled={pending || !changed || invalid} className="h-12 text-base">
        {pending ? "Guardando…" : "Guardar"}
      </Button>
      <p role="status" className={`min-h-5 text-sm ${message.error ? "text-destructive" : "text-muted-foreground"}`}>
        {message.error ?? (message.done ? "Guardado. El reloj las recibe en menos de un minuto." : "")}
      </p>
    </form>
  );
}
