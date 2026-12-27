import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { countdownRows, daysUntil } from "../lib/countdown.ts";

const { cases } = JSON.parse(readFileSync(new URL("../shared/countdown-cases.json", import.meta.url), "utf8"));
for (const c of cases) {
  test(`cuenta regresiva: ${c.name}`, () => {
    if (!c.rows) return assert.ok(daysUntil(c.date, c.today) < 0);
    const rows = countdownRows(c.title, c.date, c.today);
    assert.ok(rows.every((row) => row.length === 20));
    assert.deepEqual(rows.map((row) => row.trim()), c.rows);
  });
}
