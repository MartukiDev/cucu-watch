"use client";

import { useActionState, useState } from "react";
import { LcdPreview } from "@/components/lcd-preview";
import { Button } from "@/components/ui/button";
import { Label } from "@/components/ui/label";
import { Textarea } from "@/components/ui/textarea";
import { MESSAGE_MAX, paginate } from "@/lib/lcd";
import { sendMessage, type SendState } from "./actions";

export function Composer() {
  const [text, setText] = useState("");
  const [state, action, pending] = useActionState<SendState, FormData>(async (previous, form) => {
    const next = await sendMessage(previous, form);
    if (!next.error) setText("");
    return next;
  }, {});
  const length = [...text.normalize("NFC").trim()].length;

  return (
    <form action={action} className="grid gap-5">
      <LcdPreview text={text} />
      <div className="grid gap-2">
        <div className="flex items-baseline justify-between">
          <Label htmlFor="text">Tu mensaje</Label>
          <span className={`text-sm tabular-nums ${length > MESSAGE_MAX ? "text-destructive" : "text-muted-foreground"}`}>
            {length}/{MESSAGE_MAX}
          </span>
        </div>
        <Textarea id="text" name="text" rows={3} value={text} readOnly={pending}
          onChange={(event) => setText(event.target.value)} className="text-base md:text-base" />
      </div>
      <p role="status" className={`min-h-5 text-sm ${state.error ? "text-destructive" : "text-muted-foreground"}`}>
        {state.error ?? (state.sent && !text ? "Mensaje enviado." : "")}
      </p>
      <Button type="submit" disabled={pending || length > MESSAGE_MAX || paginate(text).length === 0} className="h-12 text-base">
        {pending ? "Enviando…" : "Enviar"}
      </Button>
    </form>
  );
}
