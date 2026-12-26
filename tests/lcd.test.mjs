import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { messageRows, paginate, reminderRows } from "../lib/lcd.ts";

const { pages } = JSON.parse(readFileSync(new URL("../shared/lcd-cases.json", import.meta.url), "utf8"));
for (const c of pages) test(`LCD: ${c.name}`, () => assert.deepEqual(paginate(c.text), c.pages));

test("LCD: acentos descompuestos", () => assert.deepEqual(paginate("man\u0303ana a\u0301"), [["mañana á"]]));

test("LCD: encabezado y contador", () => {
  assert.deepEqual(messageRows([["hola"]], 0), ["Mensaje ♥           ", "hola                ", " ".repeat(20), " ".repeat(20)]);
  assert.equal(messageRows([["a"], ["b"]], 1)[0], "Mensaje ♥        2/2");
});

// Mismos resultados que test_alarm_screen en el firmware.
test("LCD: recordatorio", () => {
  assert.deepEqual(reminderRows(paginate("Tomar agua"), 0, "09:05"),
    ["Recordatorio   09:05", "Tomar agua          ", " ".repeat(20), " ".repeat(20)]);
  assert.deepEqual(reminderRows(paginate("🐱"), 0, "07:00"),
    [" ".repeat(20), "      ¡Alarma!      ", "       07:00        ", " ".repeat(20)]);
});
