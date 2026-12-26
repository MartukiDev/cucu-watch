"use client";

import { useState, useTransition } from "react";
import {
  AlertDialog, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogFooter, AlertDialogHeader,
  AlertDialogTitle, AlertDialogTrigger,
} from "@/components/ui/alert-dialog";
import { Button } from "@/components/ui/button";
import { deleteReminder } from "./actions";

export function DeleteButton({ id }: { id: string }) {
  const [error, setError] = useState<string>();
  const [pending, startTransition] = useTransition();
  return (
    <AlertDialog>
      <AlertDialogTrigger render={<Button type="button" variant="destructive" className="h-12 text-base" />}>
        Borrar recordatorio
      </AlertDialogTrigger>
      <AlertDialogContent>
        <AlertDialogHeader>
          <AlertDialogTitle>¿Borrar este recordatorio?</AlertDialogTitle>
          <AlertDialogDescription>
            {error ?? "Dejará de sonar en el reloj y no se puede recuperar."}
          </AlertDialogDescription>
        </AlertDialogHeader>
        <AlertDialogFooter>
          <AlertDialogCancel className="h-11">Cancelar</AlertDialogCancel>
          <Button type="button" variant="destructive" disabled={pending} className="h-11"
            onClick={() => startTransition(async () => setError((await deleteReminder(id))?.error))}>
            {pending ? "Borrando…" : "Borrar"}
          </Button>
        </AlertDialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  );
}
