import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { messageRows, paginate } from "../lib/lcd.ts";

const { pages } = JSON.parse(readFileSync(new URL("../shared/lcd-cases.json", import.meta.url), "utf8"));
for (const c of pages) test(`LCD: ${c.name}`, () => assert.deepEqual(paginate(c.text), c.pages));

test("LCD: acentos descompuestos", () => assert.deepEqual(paginate("man\u0303ana a\u0301"), [["mañana á"]]));

test("LCD: encabezado y contador", () => {
  assert.deepEqual(messageRows([["hola"]], 0), ["Mensaje ♥           ", "hola                ", " ".repeat(20), " ".repeat(20)]);
  assert.equal(messageRows([["a"], ["b"]], 1)[0], "Mensaje ♥        2/2");
});
