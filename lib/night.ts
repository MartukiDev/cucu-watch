/** Mismas reglas que firmware/lib/cucu_core/src/night.h (shared/night-cases.json). */
export type DisplaySettings = {
  night_start: string; // 23:00:00
  night_end: string;
  night_display_off: boolean;
  display_on: boolean;
  display_on_at: string | null;
};

const minutes = (time: string) => Number(time.slice(0, 2)) * 60 + Number(time.slice(3, 5));

export function isNight(s: Pick<DisplaySettings, "night_start" | "night_end">, time: string): boolean {
  const [now, start, end] = [minutes(time), minutes(s.night_start), minutes(s.night_end)];
  if (start === end) return false;
  return start < end ? now >= start && now < end : now >= start || now < end;
}

/** `time` es la hora de Chile correspondiente a `now`. */
export function isDark(s: DisplaySettings, now: Date, time: string): boolean {
  if (!s.display_on) return true;
  if (!s.night_display_off || !isNight(s, time)) return false;
  const intoNight = (minutes(time) - minutes(s.night_start) + 1440) % 1440;
  const turnedOn = s.display_on_at ? Date.parse(s.display_on_at) : 0;
  return turnedOn < now.getTime() - (intoNight + 1) * 60_000;
}
