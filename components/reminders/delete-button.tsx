"use client";

import { useState, useTransition } from "react";
import {
  AlertDialog, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogFooter, AlertDialogHeader,
  AlertDialogTitle, AlertDialogTrigger,
} from "@/components/ui/alert-dialog";
import { Button } from "@/components/ui/button";
import { KINDS, type Kind } from "@/lib/kinds";
import { deleteReminder } from "./actions";

export function DeleteButton({ kind, id }: { kind: Kind; id: string }) {
  const [error, setError] = useState<string>();
  const [pending, startTransition] = useTransition();
  return (
    <AlertDialog>
      <AlertDialogTrigger render={<Button type="button" variant="destructive" className="h-12 text-base" />}>
        {KINDS[kind].delete}
      </AlertDialogTrigger>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>{KINDS[kind].confirm}</AlertDialogTitle>
          <AlertDialogDescription>
            {error ?? "Dejará de sonar en el reloj y no se puede recuperar."}
          </AlertDialogDescription>
        </AlertDialogHeader>
        <AlertDialogFooter>
          <AlertDialogCancel className="h-11">Cancelar</AlertDialogCancel>
          <Button type="button" variant="destructive" disabled={pending} className="h-11"
            onClick={() => startTransition(async () => setError((await deleteReminder(kind, id))?.error))}>
            {pending ? "Borrando…" : "Borrar"}
          </Button>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  );
}
