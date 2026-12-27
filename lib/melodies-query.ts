import "server-only";
import { MELODY_COLUMNS, type Melody } from "@/lib/melody";
import { createClient } from "@/lib/supabase/server";

export async function getMelodies(): Promise<Melody[]> {
  const supabase = await createClient();
  const { data, error } = await supabase.from("melodies").select(MELODY_COLUMNS).order("created_at").order("name").returns<Melody[]>();
  if (error) throw new Error("No se pudieron cargar las melodías", { cause: error });
  return data;
}
