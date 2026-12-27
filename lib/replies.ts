import { toLcd } from "./lcd.ts";

export const REPLIES_MAX = 8;
export const REPLY_MAX = 18; // una fila del menú del reloj

export const cleanReply = (text: string) => text.normalize("NFC").trim().replace(/\s+/g, " ");

/** Letras que ocupa en el reloj: "…" son tres y algunos emojis desaparecen. */
export const replyLength = (text: string) => Math.max(toLcd(cleanReply(text)).trim().length, [...cleanReply(text)].length);

export function replyError(text: string): string | undefined {
  if (!toLcd(text).trim()) return "El reloj no puede mostrar esta respuesta. Agrega algunas letras.";
  if (replyLength(text) > REPLY_MAX) return `Usa hasta ${REPLY_MAX} letras.`;
}
