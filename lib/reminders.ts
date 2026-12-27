/** Mismas reglas de repetición que firmware/lib/cucu_core (shared/reminder-cases.json). */
export type Repeat = "una_vez" | "diaria" | "semanal" | "anual";

export type Reminder = {
  id: string;
  created_by: string;
  text: string | null;
  local_date: string; // 2026-12-26
  local_time: string; // 09:00:00
  repeat: Repeat;
  weekdays: number | null; // lunes = 1 ... domingo = 64
  paused: boolean;
  shared: boolean;
  melody_id: string | null;
};

export const REMINDER_COLUMNS = "id, created_by, text, local_date, local_time, repeat, weekdays, paused, shared, melody_id";
export const REMINDER_MAX = 60;
export const WEEKDAYS = ["lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo"];

const DAY_MS = 86_400_000;
const toDay = (date: string) => Date.parse(`${date}T00:00:00Z`) / DAY_MS;
const fromDay = (day: number) => new Date(day * DAY_MS).toISOString().slice(0, 10);
const isLeap = (year: number) => (year % 4 === 0 && year % 100 !== 0) || year % 400 === 0;

export function occursOn(r: Pick<Reminder, "repeat" | "weekdays" | "local_date">, date: string): boolean {
  if (date < r.local_date) return false;
  switch (r.repeat) {
    case "una_vez": return date === r.local_date;
    case "diaria": return true;
    case "semanal": return Boolean((r.weekdays ?? 0) & (1 << ((toDay(date) + 3) % 7)));
    case "anual": {
      const monthDay = r.local_date.slice(5);
      return date.slice(5) === (monthDay === "02-29" && !isLeap(Number(date.slice(0, 4))) ? "02-28" : monthDay);
    }
  }
}

/** Fecha y hora actuales en Chile: "2026-12-26T09:00". */
export function nowInChile(now = new Date()): string {
  return new Intl.DateTimeFormat("sv-SE", {
    timeZone: "America/Santiago", dateStyle: "short", timeStyle: "short",
  }).format(now).replace(" ", "T");
}

/** Próxima vez que suena después de `now` ("2026-12-26T09:00"), o null si ya no suena. */
export function nextOccurrence(r: Reminder, now: string): string | null {
  if (r.paused) return null;
  const time = r.local_time.slice(0, 5);
  const today = now.slice(0, 10);
  const first = toDay(r.local_date > today ? r.local_date : today);
  for (let day = first; day <= first + 366; day++) {
    const at = `${fromDay(day)}T${time}`;
    if (at > now && occursOn(r, at.slice(0, 10))) return at;
  }
  return null;
}

const dateFormat = new Intl.DateTimeFormat("es-CL", { weekday: "long", day: "numeric", month: "long", timeZone: "UTC" });
const dayMonth = new Intl.DateTimeFormat("es-CL", { day: "numeric", month: "long", timeZone: "UTC" });
const fullDate = new Intl.DateTimeFormat("es-CL", { dateStyle: "long", timeZone: "UTC" });
const utc = (date: string) => new Date(`${date}T00:00:00Z`);

/** "hoy", "mañana" o "lunes 28 de diciembre". */
export function describeDay(date: string, now: string): string {
  const days = toDay(date) - toDay(now.slice(0, 10));
  if (days === 0) return "hoy";
  if (days === 1) return "mañana";
  return dateFormat.format(utc(date)).replace(",", "");
}

export function describeRepeat(r: Pick<Reminder, "repeat" | "weekdays" | "local_date">): string {
  switch (r.repeat) {
    case "una_vez": return fullDate.format(utc(r.local_date));
    case "diaria": return "Todos los días";
    case "anual": return `Cada ${dayMonth.format(utc(r.local_date))}`;
    case "semanal": {
      const mask = r.weekdays ?? 0;
      if (mask === 127) return "Todos los días";
      if (mask === 31) return "Lunes a viernes";
      if (mask === 96) return "Sábado y domingo";
      const names = WEEKDAYS.filter((_, i) => mask & (1 << i));
      const text = new Intl.ListFormat("es", { type: "conjunction" }).format(names);
      return text.charAt(0).toUpperCase() + text.slice(1);
    }
  }
}
