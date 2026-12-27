import { toLcd } from "./lcd.ts";

/**
 * Melodías en RTTTL ("Nombre:d=4,o=5,b=120:c,e,g"). El reloj no lo interpreta: recibe `notes`,
 * pares [hz, ms] donde 0 Hz es silencio.
 */
export type Melody = { id: string; name: string; rtttl: string; notes: number[] };
export type Note = { hz: number; ms: number };

export const MELODY_COLUMNS = "id, name, rtttl, notes";
export const MELODIES_MAX = 10;
export const NAME_MAX = 18; // una fila del menú del reloj
export const NOTES_MAX = 150;
export const DURATION_MAX_MS = 30_000; // lo que suena una alarma
/** Silencio al final de cada nota, para que dos iguales no se junten. Igual que en sound.cpp. */
export const GAP_MS = 20;

export type Parsed = { name: string; notes: Note[]; ms: number } | { error: string };

const PITCHES: Record<string, number> = { c: 0, d: 2, e: 4, f: 5, g: 7, a: 9, b: 11, h: 11 };
const NOTE = /^(1|2|4|8|16|32)?([a-hp])([#_]?)(\.?)([4-7])?(\.?)$/;

export function parseRtttl(source: string): Parsed {
  const text = source.trim();
  if (!text) return { error: "Agrega algunas notas." };
  const parts = text.split(":");
  if (parts.length !== 1 && parts.length !== 3) {
    return { error: "El código debe tener tres partes separadas por dos puntos: nombre, ajustes y notas." };
  }
  const [name, header, body] = parts.length === 3 ? parts : ["", "", parts[0]];
  const defaults = { d: 4, o: 6, b: 63 };
  for (const item of header.toLowerCase().split(",").map((s) => s.replace(/\s/g, "")).filter(Boolean)) {
    const match = /^([a-z])=(\d+)$/.exec(item);
    if (!match) return { error: `No se entiende el ajuste "${item}".` };
    if (match[1] in defaults) defaults[match[1] as keyof typeof defaults] = Number(match[2]);
  }
  if (![1, 2, 4, 8, 16, 32].includes(defaults.d)) return { error: "La duración (d) debe ser 1, 2, 4, 8, 16 o 32." };
  if (defaults.o < 4 || defaults.o > 7) return { error: "La octava (o) debe estar entre 4 y 7." };
  if (defaults.b < 25 || defaults.b > 900) return { error: "La velocidad (b) debe estar entre 25 y 900." };

  const notes: Note[] = [];
  let ms = 0;
  for (const token of body.toLowerCase().split(",").map((s) => s.replace(/\s/g, "")).filter(Boolean)) {
    const match = NOTE.exec(token);
    if (!match) return { error: `No se entiende la nota "${token}".` };
    const [, duration, letter, sharp, dot, octave, lateDot] = match;
    const length = (240_000 / defaults.b / Number(duration ?? defaults.d)) * (dot || lateDot ? 1.5 : 1);
    const midi = 12 * (Number(octave ?? defaults.o) + 1) + PITCHES[letter] + (sharp ? 1 : 0);
    const note = { hz: letter === "p" ? 0 : Math.round(440 * 2 ** ((midi - 69) / 12)), ms: Math.round(length) };
    if (note.ms < GAP_MS * 2) return { error: "Hay notas demasiado cortas. Baja la velocidad." };
    notes.push(note);
    ms += note.ms;
  }
  if (!notes.some((note) => note.hz > 0)) return { error: "Agrega algunas notas." };
  if (notes.length > NOTES_MAX) return { error: `Usa hasta ${NOTES_MAX} notas. Esta tiene ${notes.length}.` };
  if (ms > DURATION_MAX_MS) return { error: `Puede durar hasta 30 segundos. Esta dura ${Math.round(ms / 1000)}.` };
  return { name: name.trim(), notes, ms };
}

/** Separa el código pegado en sus partes editables, sin validar las notas. */
export function splitRtttl(source: string): { name: string; header: string; body: string } | null {
  const parts = source.trim().split(":");
  return parts.length === 3 ? { name: parts[0].trim(), header: parts[1].trim(), body: parts[2].trim() } : null;
}

export const flatten = (notes: Note[]) => notes.flatMap(({ hz, ms }) => [hz, ms]);
export const unflatten = (notes: number[]): Note[] =>
  Array.from({ length: notes.length >> 1 }, (_, i) => ({ hz: notes[2 * i], ms: notes[2 * i + 1] }));

export const cleanName = (name: string) => name.normalize("NFC").trim().replace(/\s+/g, " ");
export function nameError(name: string): string | undefined {
  const lcd = toLcd(cleanName(name)).trim();
  if (!lcd) return "Escribe un nombre que el reloj pueda mostrar.";
  if (Math.max(lcd.length, [...cleanName(name)].length) > NAME_MAX) return `El nombre puede tener hasta ${NAME_MAX} letras.`;
}
