import { LCD_COLS, toLcd } from "./lcd.ts";

/** Mismas reglas que firmware/lib/cucu_core/src/countdown.cpp (shared/countdown-cases.json). */
export type Countdown = { id: string; name: string; target_date: string };

export const COUNTDOWN_MAX = 3;

const DAY_MS = 86_400_000;
const utc = (date: string) => new Date(`${date}T00:00:00Z`);
const dayAndMonth = new Intl.DateTimeFormat("es-CL", { day: "numeric", month: "long", timeZone: "UTC" });

export const daysUntil = (date: string, today: string) => (utc(date).getTime() - utc(today).getTime()) / DAY_MS;

export function describeDays(days: number): string {
  return days === 0 ? "¡Es hoy! ♥" : days === 1 ? "Falta 1 día" : `Faltan ${days} días`;
}

/** Las 4 filas del LCD. */
export function countdownRows(name: string, date: string, today: string): string[] {
  const center = (text: string) =>
    (" ".repeat(Math.floor((LCD_COLS - Math.min(text.length, LCD_COLS)) / 2)) + text).slice(0, LCD_COLS).padEnd(LCD_COLS);
  const days = date ? daysUntil(date, today) : -1;
  return [center(toLcd(name).trim()), center(""), center(days >= 0 ? describeDays(days) : ""),
    center(days >= 0 ? dayAndMonth.format(utc(date)) : "")];
}
