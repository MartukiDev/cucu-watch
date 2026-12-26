"use client";

import { useEffect, useState, useTransition } from "react";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { saveCity, type City } from "./actions";

type Result = { id: number; name: string; admin1?: string; country?: string; latitude: number; longitude: number };
type Search = { query: string; results: Result[]; failed: boolean };

export function CityPicker({ current }: { current: string }) {
  const [query, setQuery] = useState("");
  const [search, setSearch] = useState<Search | null>(null);
  const [status, setStatus] = useState<{ error?: string; text?: string }>({});
  const [pending, startTransition] = useTransition();
  const term = query.trim();

  useEffect(() => {
    if (term.length < 2) return;
    const abort = new AbortController();
    const timer = setTimeout(async () => {
      try {
        const params = new URLSearchParams({ name: term, count: "6", language: "es" });
        const response = await fetch(`https://geocoding-api.open-meteo.com/v1/search?${params}`, { signal: abort.signal });
        if (!response.ok) throw new Error(String(response.status));
        const { results = [] } = (await response.json()) as { results?: Result[] };
        setSearch({ query: term, results, failed: false });
      } catch {
        if (!abort.signal.aborted) setSearch({ query: term, results: [], failed: true });
      }
    }, 350);
    return () => {
      clearTimeout(timer);
      abort.abort();
    };
  }, [term]);

  function choose(result: Result) {
    const name = [result.name, result.admin1, result.country].filter(Boolean).join(", ");
    const city: City = { name, latitude: result.latitude, longitude: result.longitude };
    startTransition(async () => {
      const { error } = await saveCity(city);
      setStatus(error ? { error } : { text: "Guardado. El clima se actualiza en un minuto." });
      if (!error) setQuery("");
    });
  }

  const found = term.length >= 2 && search?.query === term ? search : null;
  return (
    <section className="grid gap-4">
      <div>
        <h2 className="text-lg font-medium">Ciudad del clima</h2>
        <p className="mt-1 text-muted-foreground">{current}</p>
      </div>
      <div className="grid gap-2">
        <Label htmlFor="city">Buscar otra ciudad</Label>
        <Input id="city" type="search" autoComplete="off" value={query} disabled={pending}
          onChange={(event) => { setQuery(event.target.value); setStatus({}); }} className="h-12 text-base md:text-base" />
      </div>
      {found && found.results.length > 0 && (
        <ul className="divide-y rounded-lg border">
          {found.results.map((result) => (
            <li key={result.id}>
              <button type="button" disabled={pending} onClick={() => choose(result)}
                className="block min-h-12 w-full px-4 py-2.5 text-left outline-none hover:bg-muted focus-visible:ring-3 focus-visible:ring-ring/50 disabled:opacity-50">
                {result.name}
                <span className="block text-sm text-muted-foreground">
                  {[result.admin1, result.country].filter(Boolean).join(", ")}
                </span>
              </button>
            </li>
          ))}
        </ul>
      )}
      <p role="status" className={`min-h-5 text-sm ${status.error || found?.failed ? "text-destructive" : "text-muted-foreground"}`}>
        {pending ? "Guardando…"
          : status.error ?? status.text
          ?? (found?.failed ? "No se pudo buscar. Revisa tu conexión." : found?.results.length === 0 ? "No encontramos esa ciudad." : "")}
      </p>
    </section>
  );
}
