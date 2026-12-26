/**
 * Mismas reglas que firmware/lib/cucu_core (lcd_text y pages). Ambos se prueban
 * con shared/lcd-cases.json: si cambias algo aquí, cámbialo también allá.
 */
export const LCD_COLS = 20;
export const TEXT_ROWS = 3;
export const PAGE_MS = 4000;
export const MESSAGE_MAX = 280;

// Lo que el LCD puede mostrar aparte de ASCII: ROM A00 y caracteres propios.
const DIRECT = new Set("áéíóú¿¡♥ñü°");
const REPLACE: Record<string, string> = {
  "\t": " ", "\u00a0": " ", "\\": "/", "~": "-", Ñ: "ñ", º: "°",
  "‘": "'", "’": "'", "´": "'", "“": '"', "”": '"', "«": '"', "»": '"',
  "–": "-", "—": "-", "…": "...", "€": "EUR",
};
for (const [plain, accented] of Object.entries({
  A: "ÀÁÂÃÄ", E: "ÈÉÊË", I: "ÌÍÎÏ", O: "ÒÓÔÕÖ", U: "ÙÚÛÜ", C: "Ç",
  a: "àâãä", e: "èêë", i: "ìîï", o: "òôõö", u: "ùû", c: "ç",
})) for (const char of accented) REPLACE[char] = plain;

const FACES: Record<string, string> = {
  "🙂": ":)", "😊": ":)", "☺": ":)", "😀": ":D", "😃": ":D", "😄": ":D", "😁": ":D", "😂": ":D", "🤣": ":D",
  "😉": ";)", "😘": ":*", "😚": ":*", "😙": ":*", "😗": ":*", "😢": ":(", "😭": ":(", "🙁": ":(", "☹": ":(",
};

function isHeart(cp: number) {
  return cp === 0x2665 || cp === 0x2764 || cp === 0x2763 || (cp >= 0x1f493 && cp <= 0x1f49f) ||
    cp === 0x1f5a4 || cp === 0x1f90d || cp === 0x1f90e || cp === 0x1f9e1 || (cp >= 0x1fa75 && cp <= 0x1fa77);
}

/** Texto tal como lo muestra el LCD: un carácter por celda. */
export function toLcd(text: string): string {
  let out = "";
  for (const char of text.normalize("NFC")) {
    const cp = char.codePointAt(0)!;
    if (REPLACE[char] !== undefined) out += REPLACE[char];
    else if (char === "\n" || (cp >= 0x20 && cp < 0x7f) || DIRECT.has(char)) out += char;
    else if (isHeart(cp)) out += "♥";
    else out += FACES[char] ?? "";
  }
  return out;
}

/** Páginas de hasta 3 líneas de 20 columnas. Vacío si no hay nada que mostrar. */
export function paginate(text: string): string[][] {
  const lines: string[] = [];
  for (const paragraph of toLcd(text).split("\n")) {
    let line = "";
    for (let word of paragraph.split(" ")) {
      if (!word) continue;
      if (line && line.length + 1 + word.length <= LCD_COLS) {
        line += ` ${word}`;
        continue;
      }
      if (line) lines.push(line);
      while (word.length > LCD_COLS) {
        lines.push(word.slice(0, LCD_COLS));
        word = word.slice(LCD_COLS);
      }
      line = word;
    }
    if (line) lines.push(line);
  }
  const pages: string[][] = [];
  for (let i = 0; i < lines.length; i += TEXT_ROWS) pages.push(lines.slice(i, i + TEXT_ROWS));
  return pages;
}

/** Las 4 filas completas del LCD para una página, con el encabezado. */
export function messageRows(pages: string[][], page: number): string[] {
  const counter = pages.length > 1 ? `${page + 1}/${pages.length}` : "";
  const header = "Mensaje ♥".padEnd(LCD_COLS - counter.length) + counter;
  const body = pages[page] ?? [];
  return [header, ...Array.from({ length: TEXT_ROWS }, (_, i) => body[i] ?? "")].map((row) => row.padEnd(LCD_COLS));
}

/** Igual que alarmScreen en el firmware: sin texto que mostrar, solo la hora. */
export function reminderRows(pages: string[][], page: number, time: string): string[] {
  const center = (text: string) => " ".repeat(Math.floor((LCD_COLS - text.length) / 2)) + text;
  const rows = pages.length
    ? ["Recordatorio".padEnd(LCD_COLS - time.length) + time, ...pages[page]]
    : ["", center("¡Alarma!"), center(time)];
  return Array.from({ length: TEXT_ROWS + 1 }, (_, i) => (rows[i] ?? "").padEnd(LCD_COLS));
}
