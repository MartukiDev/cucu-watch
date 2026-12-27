"use client";

import { Delete, Play, Square } from "lucide-react";
import Link from "next/link";
import { startTransition, useActionState, useState } from "react";
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import { Label } from "@/components/ui/label";
import { Textarea } from "@/components/ui/textarea";
import { NAME_MAX, nameError, parseRtttl, splitRtttl, type Melody, type Note } from "@/lib/melody";
import { saveMelody, type SaveState } from "./actions";
import { usePlayer } from "./use-player";

const WHITE = [["c", "Do"], ["d", "Re"], ["e", "Mi"], ["f", "Fa"], ["g", "Sol"], ["a", "La"], ["b", "Si"]];
const BLACK = [["c#", "Do sostenido", 1], ["d#", "Re sostenido", 2], ["f#", "Fa sostenido", 4], ["g#", "Sol sostenido", 5], ["a#", "La sostenido", 6]] as const;
const LENGTHS = [{ value: "2", label: "Larga" }, { value: "4", label: "Normal" }, { value: "8", label: "Corta" }, { value: "16", label: "Muy corta" }];
const OCTAVES = [{ value: "5", label: "Grave" }, { value: "6", label: "Media" }, { value: "7", label: "Aguda" }];
const DEFAULT_HEADER = "d=4,o=6,b=140";
const choice =
  "flex h-11 cursor-pointer items-center justify-center rounded-lg border text-sm has-checked:border-primary has-checked:bg-primary has-checked:text-primary-foreground has-focus-visible:ring-3 has-focus-visible:ring-ring/50";

/** Dibujo de las notas: ancho según duración, alto según el tono. */
function Notes({ notes }: { notes: Note[] }) {
  const pitches = notes.filter((n) => n.hz).map((n) => Math.log2(n.hz));
  const low = Math.min(...pitches);
  const range = Math.max(...pitches) - low || 1;
  return (
    <div aria-hidden className="flex h-20 gap-px rounded-lg bg-muted p-2">
      {notes.map((note, i) => (
        <span key={i} className="relative h-full" style={{ flex: `${note.ms} 1 0` }}>
          {note.hz > 0 && (
            <span className="absolute inset-x-0 h-2 rounded-full bg-primary"
              style={{ bottom: `${((Math.log2(note.hz) - low) / range) * 86}%` }} />
          )}
        </span>
      ))}
    </div>
  );
}

function Choices({ legend, name, options, value, onChange }: {
  legend: string; name: string; options: { value: string; label: string }[]; value: string; onChange: (value: string) => void;
}) {
  return (
    <fieldset>
      <legend className="mb-2 text-sm font-medium">{legend}</legend>
      <div className="grid auto-cols-fr grid-flow-col gap-1.5">
        {options.map((option) => (
          <label key={option.value} className={choice}>
            <input type="radio" name={name} value={option.value} checked={value === option.value}
              onChange={() => onChange(option.value)} className="sr-only" />
            {option.label}
          </label>
        ))}
      </div>
    </fieldset>
  );
}

export function MelodyForm({ melody }: { melody?: Melody }) {
  const [state, action, pending] = useActionState<SaveState, FormData>(saveMelody.bind(null, melody?.id ?? null), {});
  const [name, setName] = useState(melody?.name ?? "");
  const [pastedName, setPastedName] = useState("");
  // Una sola fuente: el código. El teclado agrega notas al final.
  const [code, setCode] = useState(melody?.rtttl ?? "");
  const [length, setLength] = useState("4");
  const [octave, setOctave] = useState("6");
  const { play, stop, playing } = usePlayer();

  const parsed = parseRtttl(code);
  const song = "error" in parsed ? null : parsed;
  const parts = splitRtttl(code) ?? { name: "", header: DEFAULT_HEADER, body: code.includes(":") ? "" : code };
  const tempo = Number(/b\s*=\s*(\d+)/i.exec(parts.header)?.[1] ?? 63);
  const badName = name.trim() ? nameError(name) : undefined;
  const build = (header: string, body: string) => `Cucu:${header}:${body}`;

  function edit(next: string) {
    stop();
    setCode(next);
  }
  function paste(next: string) {
    edit(next);
    const pasted = splitRtttl(next)?.name;
    if (pasted && (!name.trim() || name === pastedName)) { // no pisa uno escrito a mano
      setName(pasted.slice(0, NAME_MAX));
      setPastedName(pasted.slice(0, NAME_MAX));
    }
  }
  function add(pitch: string) {
    const token = pitch === "p" ? `${length}p` : `${length}${pitch}${octave}`;
    edit(build(parts.header, [parts.body.replace(/,\s*$/, ""), token].filter(Boolean).join(",")));
    const heard = parseRtttl(`x:b=${Math.min(Math.max(tempo, 60), 240)}:${token}`);
    if (!("error" in heard)) play(heard.notes);
  }
  function setTempo(value: number) {
    const header = /b\s*=\s*\d+/i.test(parts.header) ? parts.header.replace(/b\s*=\s*\d+/i, `b=${value}`)
      : [parts.header, `b=${value}`].filter(Boolean).join(",");
    edit(build(header, parts.body));
  }

  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        stop();
        const data = new FormData(event.currentTarget);
        startTransition(() => action(data));
      }}
      className="grid gap-7"
    >
      <div className="grid gap-2">
        <Label htmlFor="name">Nombre</Label>
        <Input id="name" name="name" required value={name} maxLength={NAME_MAX} autoComplete="off"
          onChange={(e) => setName(e.target.value)} aria-invalid={badName ? true : undefined} className="h-12 text-base md:text-base" />
        {badName && <p className="text-sm text-destructive">{badName}</p>}
      </div>

      <div className="grid gap-3">
        {song ? <Notes notes={song.notes} /> : (
          <p className={`grid h-20 place-items-center rounded-lg bg-muted px-4 text-center text-sm ${parts.body || code ? "text-destructive" : "text-muted-foreground"}`}>
            {code.trim() && "error" in parsed ? parsed.error : "Toca las teclas para componer, o pega un código más abajo."}
          </p>
        )}
        <div className="flex items-center gap-2">
          <Button type="button" disabled={!song} className="h-12 flex-1 text-base" variant="outline"
            onClick={() => (playing ? stop() : song && play(song.notes))}>
            {playing ? <Square aria-hidden className="size-5" /> : <Play aria-hidden className="size-5" />}
            {playing ? "Detener" : "Escuchar"}
          </Button>
          <Button type="button" variant="outline" disabled={!parts.body} aria-label="Borrar la última nota" className="size-12"
            onClick={() => edit(build(parts.header, parts.body.replace(/,?[^,]*,?\s*$/, "")))}>
            <Delete aria-hidden className="size-5" />
          </Button>
        </div>
        <p className="text-sm text-muted-foreground tabular-nums">
          {song ? `${song.notes.length} notas, ${(song.ms / 1000).toLocaleString("es-CL", { maximumFractionDigits: 1 })} segundos` : "Hasta 150 notas y 30 segundos."}
        </p>
      </div>

      <div className="grid gap-4">
        <div role="group" aria-label="Teclado" className="relative grid h-40 grid-cols-7 gap-1 select-none">
          {WHITE.map(([pitch, label]) => (
            <button key={pitch} type="button" onClick={() => add(pitch)}
              className="flex touch-manipulation items-end justify-center rounded-b-lg border bg-white pb-3 text-sm text-black outline-none focus-visible:ring-3 focus-visible:ring-ring/50 active:bg-muted">
              {label}
            </button>
          ))}
          {BLACK.map(([pitch, label, after]) => (
            <button key={pitch} type="button" aria-label={label} onClick={() => add(pitch)}
              style={{ left: `calc(${(after / 7) * 100}% - 4.5%)` }}
              className="absolute top-0 h-24 w-[9%] touch-manipulation rounded-b-md bg-black outline-none focus-visible:ring-3 focus-visible:ring-ring/50 active:bg-neutral-700" />
          ))}
        </div>
        <Button type="button" variant="outline" className="h-11" onClick={() => add("p")}>Silencio</Button>
        <Choices legend="Duración de la nota" name="length" options={LENGTHS} value={length} onChange={setLength} />
        <Choices legend="Tono" name="octave" options={OCTAVES} value={octave} onChange={setOctave} />
        <div className="grid gap-2">
          <Label htmlFor="tempo">Velocidad</Label>
          <input id="tempo" type="range" min={60} max={300} step={5} value={Math.min(Math.max(tempo, 60), 300)}
            onChange={(e) => setTempo(Number(e.target.value))} className="h-11 w-full accent-primary" />
        </div>
      </div>

      <div className="grid gap-2">
        <Label htmlFor="rtttl">Código RTTTL</Label>
        <Textarea id="rtttl" name="rtttl" rows={4} value={code} onChange={(e) => paste(e.target.value)} maxLength={2000}
          spellCheck={false} autoCapitalize="off" autoCorrect="off" aria-describedby="rtttl-help" className="font-mono text-base md:text-sm" />
        <p id="rtttl-help" className="text-sm text-muted-foreground">
          Es el formato de los tonos de celulares antiguos. Busca el nombre de una canción junto a «RTTTL», copia el código y pégalo aquí.
        </p>
      </div>

      <div className="grid gap-3">
        <p role="alert" className="min-h-5 text-sm text-destructive">{state.error}</p>
        <Button type="submit" disabled={pending || !song || Boolean(badName)} className="h-12 text-base">
          {pending ? "Guardando…" : "Guardar"}
        </Button>
        <Link href="/melodias" className="flex h-12 items-center justify-center rounded-lg font-medium">Cancelar</Link>
      </div>
    </form>
  );
}
