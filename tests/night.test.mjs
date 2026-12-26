import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { isDark, isNight } from "../lib/night.ts";

const { cases } = JSON.parse(readFileSync(new URL("../shared/night-cases.json", import.meta.url), "utf8"));
const now = new Date("2026-12-26T12:00:00Z");
for (const c of cases) {
  test(`noche: ${c.name}`, () => {
    const s = {
      night_start: `${c.start}:00`, night_end: `${c.end}:00`, night_display_off: c.off_at_night, display_on: c.on,
      display_on_at: c.on_ago === undefined ? null : new Date(now.getTime() - c.on_ago * 60_000).toISOString(),
    };
    assert.equal(isNight(s, c.now), c.night);
    assert.equal(isDark(s, now, c.now), c.dark);
  });
}
