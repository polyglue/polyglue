// Generated JS records and variants compare by content: every NaN equals every other NaN, 0 differs from -0, and equal values hash alike. Records are plain JavaScript values, so the check never loads the WebAssembly module.
import assert from "node:assert/strict";

import { Access, Fault, Measures, Moment, Outcomes, PairInt32Float64, Point, Scene, Shape, Tone, Voucher } from "../generated/js/shapes.mjs";

function measures(changes = {}) {
    const value = { weights: [NaN, 2.5], samples: new Float32Array([NaN, -0]), scores: new Map(Object.entries({ x: NaN, y: 1 })), ...changes };
    return new Measures(value.weights, value.samples, new Uint8Array([1]), value.scores);
}

function outcomes(changes = {}) {
    const value = { outcome: { ok: true, value: new Point(NaN, 0) }, check: { ok: true, value: NaN }, done: { ok: true }, ...changes };
    return new Outcomes(value.outcome, value.check, value.done);
}

function scene(changes = {}) {
    const value = { name: "hall", shapes: [Shape.Circle(NaN), Shape.Dot()], measures: measures(), outcomes: outcomes(), ...changes };
    const moment = new Moment("2026-12-15", changes.at ?? new Date(5), changes.span ?? 7, "00000000-0000-4000-8000-000000000001");
    return new Scene(value.name, Tone.Warm, [new Point(0, -0)], new Set(["a", "b"]), value.shapes, new Uint8Array([1, 2]), new PairInt32Float64(1, NaN), Access.Read, value.measures, value.outcomes, moment, { origin: new Point(NaN, 1) });
}

assert.ok(new Point(NaN, 0).equals(new Point(-NaN, 0)), "NaN equals NaN");
assert.ok(!new Point(0, 0).equals(new Point(-0, 0)), "0 differs from -0");
assert.equal(new Point(1, NaN).hashCode(), new Point(1, NaN).hashCode(), "NaNs hash alike");
assert.ok(scene().equals(scene()), "a scene equals its copy");
assert.equal(scene().hashCode(), scene().hashCode(), "equal scenes hash alike");
assert.ok(!scene().equals({ ...scene() }), "a plain object is not a scene");
assert.ok(!scene({ name: "café" }).equals(scene({ name: "café" })), "composed and decomposed text differ");
assert.ok(!scene({ measures: measures({ weights: [NaN, 2.25] }) }).equals(scene()), "list contents compare");
assert.ok(!scene({ measures: measures({ samples: new Float32Array([NaN, 0]) }) }).equals(scene()), "fixed arrays compare with the float rule");
assert.ok(!scene({ measures: measures({ scores: new Map(Object.entries({ x: NaN, y: -1 })) }) }).equals(scene()), "map values compare");
assert.equal(scene({ measures: measures({ scores: new Map(Object.entries({ y: 1, x: NaN })) }) }).hashCode(), scene().hashCode(), "map hashes ignore entry order");
assert.ok(!scene({ shapes: [Shape.Circle(NaN), Shape.Polygon([])] }).equals(scene()), "variant cases compare");
assert.ok(!scene({ outcomes: outcomes({ outcome: { ok: false, error: new Fault(3) } }) }).equals(scene()), "result branches compare");
assert.ok(!scene({ outcomes: outcomes({ check: { ok: false, error: Tone.Cool } }) }).equals(scene()), "an enum error result compares its branch");
assert.ok(!scene({ outcomes: outcomes({ done: { ok: false, error: new Fault(1) } }) }).equals(scene()), "a void result compares its branch");
assert.ok(Shape.equals(Shape.Circle(NaN), Shape.Circle(NaN)), "variants compare by content");
assert.ok(!Shape.equals(Shape.Circle(0), Shape.Circle(-0)), "variant payloads keep the sign of zero");
assert.equal(Shape.hashCode(Shape.Polygon([new Point(1, 2)])), Shape.hashCode(Shape.Polygon([new Point(1, 2)])), "equal variants hash alike");
assert.ok(!scene({ at: new Date(6) }).equals(scene()), "an instant compares by its time value");
assert.ok(!scene({ span: 7.5 }).equals(scene()) && scene({ span: 7 + 1e-9 }).equals(scene()), "a duration compares by the nanoseconds that cross");
const instant = new Date(5);
const dated = new Moment("2026-12-15", instant, 7, "00000000-0000-4000-8000-000000000001");
instant.setTime(6);
dated.at.setTime(6);
assert.equal(dated.at.getTime(), 5, "a record keeps its own copy of a Date");
const defaults = { day: "2028-02-29", opens: new Date(-1), lasts: 5_400_000, stamp: new Uint8Array([0, 127, 255]), expires: new Date("9999-12-31T23:59:59.999Z"), grace: -9_223_372_036_854.775, seal: new Uint8Array([1, 2]) };
assert.ok(new Voucher("spring").equals(new Voucher("spring", defaults)), "A voucher takes the defaults of its dates, times and bytes");
console.log("JS record equality passed");
