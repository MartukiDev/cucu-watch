"use client";

import { useEffect, useState } from "react";
import { messageRows, PAGE_MS, paginate, reminderRows } from "@/lib/lcd";

/**
 * LCD 20x4 tal como se verá en el reloj. Las páginas avanzan solas, igual que allá.
 * Con `reminderTime` dibuja un recordatorio; sin él, un mensaje.
 */
export function LcdPreview({ text, reminderTime }: { text: string; reminderTime?: string }) {
  const pages = paginate(text);
  const [tick, setTick] = useState(0);
  useEffect(() => {
    if (pages.length < 2) return;
    const timer = setInterval(() => setTick((n) => n + 1), PAGE_MS);
    return () => clearInterval(timer);
  }, [pages.length]);

  const page = pages.length ? tick % pages.length : 0;
  const rows = reminderTime === undefined
    ? messageRows(pages, page)
    : reminderRows(text.trim() ? pages : [[]], page, reminderTime); // vacío: aún no se escribe
  return (
    <figure className="grid gap-2">
      <div
        role="img"
        aria-label={pages.length ? `Vista previa: ${pages.flat().join(" ")}` : "Vista previa vacía"}
        className="rounded-xl bg-lcd-frame p-3"
      >
        <div className="grid grid-cols-20 gap-px rounded-sm bg-lcd p-2 font-mono text-[clamp(0.95rem,5.2vw,1.35rem)] leading-none text-lcd-ink">
          {rows.flatMap((row, r) =>
            [...row].map((char, c) => (
              <span key={`${r}-${c}`} className="grid h-[1.4em] place-items-center bg-lcd-cell">{char}</span>
            )),
          )}
        </div>
      </div>
      <figcaption className="text-sm text-muted-foreground">
        {pages.length > 1
          ? `${pages.length} páginas. Cambian cada ${PAGE_MS / 1000} segundos.`
          : "Así se verá en el reloj."}
      </figcaption>
    </figure>
  );
}
