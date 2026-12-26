import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { describeDay, describeRepeat, nextOccurrence, nowInChile, occursOn } from "../lib/reminders.ts";

const { occurs } = JSON.parse(readFileSync(new URL("../shared/reminder-cases.json", import.meta.url), "utf8"));
for (const c of occurs) {
  test(`repetición: ${c.name}`, () =>
    assert.equal(occursOn({ repeat: c.repeat, weekdays: c.weekdays ?? null, local_date: c.date }, c.on), c.expected));
}

const base = { local_date: "2026-12-26", local_time: "09:00:00", repeat: "una_vez", weekdays: null, paused: false };
test("próxima vez", () => {
  assert.equal(nextOccurrence(base, "2026-12-26T08:59"), "2026-12-26T09:00");
  assert.equal(nextOccurrence(base, "2026-12-26T09:00"), null);
  assert.equal(nextOccurrence({ ...base, repeat: "diaria" }, "2026-12-26T09:00"), "2026-12-27T09:00");
  assert.equal(nextOccurrence({ ...base, repeat: "semanal", weekdays: 1 }, "2026-12-26T10:00"), "2026-12-28T09:00");
  assert.equal(nextOccurrence({ ...base, repeat: "anual" }, "2026-12-26T10:00"), "2027-12-26T09:00");
  assert.equal(nextOccurrence({ ...base, local_date: "2024-02-29", repeat: "anual" }, "2026-12-26T10:00"), "2027-02-28T09:00");
  assert.equal(nextOccurrence({ ...base, paused: true }, "2026-12-26T08:00"), null);
});
test("hora de Chile en verano e invierno", () => {
  assert.equal(nowInChile(new Date("2026-12-26T03:00:00Z")), "2026-12-26T00:00");
  assert.equal(nowInChile(new Date("2026-06-26T03:30:00Z")), "2026-06-25T23:30");
});
test("descripciones", () => {
  assert.equal(describeDay("2026-12-26", "2026-12-26T10:00"), "hoy");
  assert.equal(describeDay("2026-12-27", "2026-12-26T10:00"), "mañana");
  assert.equal(describeDay("2026-12-28", "2026-12-26T10:00"), "lunes 28 de diciembre");
  assert.equal(describeRepeat({ ...base, repeat: "semanal", weekdays: 5 }), "Lunes y miércoles");
  assert.equal(describeRepeat({ ...base, repeat: "anual" }), "Cada 26 de diciembre");
});
