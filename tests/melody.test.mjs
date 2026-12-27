import assert from "node:assert/strict";
import { test } from "node:test";
import { flatten, nameError, parseRtttl, unflatten } from "../lib/melody.ts";

test("RTTTL: notas, silencios, sostenidos, puntillos y octavas", () => {
  const { name, notes, ms } = parseRtttl("Prueba: d=4, o=5, b=120 :a, 8a#, p, 8c.6, 8c6., 2A4, h");
  assert.equal(name, "Prueba");
  assert.deepEqual(notes, [
    { hz: 880, ms: 500 }, { hz: 932, ms: 250 }, { hz: 0, ms: 500 }, { hz: 1047, ms: 375 }, { hz: 1047, ms: 375 },
    { hz: 440, ms: 1000 }, { hz: 988, ms: 500 },
  ]);
  assert.equal(ms, 3500);
  assert.deepEqual(unflatten(flatten(notes)), notes);
});
test("RTTTL: valores por defecto del formato", () =>
  assert.deepEqual(parseRtttl("x::a").notes, [{ hz: 1760, ms: 952 }]));
test("RTTTL: rechaza lo que no se puede tocar", () => {
  for (const bad of ["", "x:y", "x:d=3:a", "x:o=9:a", "x:b=5:a", "x:d=4:q", "x:d=4:a9", "x:d=4:p,p", "x:zz:a",
    "x:d=32,b=900:a", `x:d=32,b=125:${"a,".repeat(151)}`, `x:d=1,b=60:${"a,".repeat(8)}`]) assert.ok(parseRtttl(bad).error, bad);
});
test("melodía: nombre", () => {
  assert.equal(nameError("Oda a la alegría"), undefined);
  for (const bad of ["", "🐱", "1234567890123456789"]) assert.ok(nameError(bad));
});
