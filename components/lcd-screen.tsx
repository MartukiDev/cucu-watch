/** Las 4 filas de 20 celdas del reloj. */
export function LcdScreen({ rows, label }: { rows: string[]; label: string }) {
  return (
    <div role="img" aria-label={label} className="rounded-xl bg-lcd-frame p-3">
      <div className="grid grid-cols-20 gap-px rounded-sm bg-lcd p-2 font-mono text-[clamp(0.95rem,5.2vw,1.35rem)] leading-none text-lcd-ink">
        {rows.flatMap((row, r) =>
          [...row].map((char, c) => (
            <span key={`${r}-${c}`} className="grid h-[1.4em] place-items-center bg-lcd-cell">{char}</span>
          )),
        )}
      </div>
    </div>
  );
}
