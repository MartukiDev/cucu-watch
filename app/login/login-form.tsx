"use client";

import { useActionState } from "react";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { login, type LoginState } from "./actions";

export function LoginForm() {
  const [state, action, pending] = useActionState<LoginState, FormData>(login, {});
  return (
    <form action={action} className="grid gap-5">
      <div className="grid gap-2">
        <Label htmlFor="email">Correo</Label>
        <Input id="email" name="email" type="email" autoComplete="username" required
          defaultValue={state.email} className="h-12 text-base" />
      </div>
      <div className="grid gap-2">
        <Label htmlFor="password">Contraseña</Label>
        <Input id="password" name="password" type="password" autoComplete="current-password" required
          className="h-12 text-base" />
      </div>
      <p role="alert" className="min-h-5 text-sm text-destructive">{state.error}</p>
      <Button type="submit" disabled={pending} className="h-12 text-base">
        {pending ? "Entrando…" : "Entrar"}
      </Button>
    </form>
  );
}
