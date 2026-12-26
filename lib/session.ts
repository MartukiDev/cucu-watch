import "server-only";
import { cache } from "react";
import { redirect } from "next/navigation";
import { createClient } from "@/lib/supabase/server";

export type Role = "emisor" | "duena";
export type Profile = { id: string; name: string; role: Role };

/** Perfil de quien entró, `null` si la cuenta no tiene perfil. Sin sesión, va a /login. */
export const getProfile = cache(async (): Promise<Profile | null> => {
  const supabase = await createClient();
  const { data } = await supabase.auth.getClaims();
  if (!data) redirect("/login");
  const { data: profile, error } = await supabase
    .from("profiles")
    .select("id, name, role")
    .eq("id", data.claims.sub)
    .maybeSingle<Profile>();
  if (error) throw new Error("No se pudo cargar el perfil", { cause: error });
  return profile;
});
