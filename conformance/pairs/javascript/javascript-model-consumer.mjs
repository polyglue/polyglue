import { LIMIT, Level, Payment } from "../generated/js/pairs.mjs";

import { JavaScriptEquality } from "./javascript-equality.mjs";
import { JavaScriptModelPartner } from "./javascript-model-partner.mjs";
import { JavaScriptOrders } from "./javascript-orders.mjs";

const { plain, full, repeated } = JavaScriptOrders;

// Each case has the type that its operations take and the value it sends.
const cases = {
    "collections.array.empty": ["Counts", plain.counts],
    "collections.array.large": ["Counts", full.counts],
    "collections.list.empty": ["Names", plain.names],
    "collections.list.large": ["Names", full.names],
    "collections.list.duplicates": ["Names", repeated.names],
    "collections.list.nested": ["Rows", plain.rows],
    "collections.set.empty": ["Tags", plain.tags],
    "collections.set.duplicates": ["Tags", repeated.tags],
    "collections.map.empty": ["Prices", plain.prices],
    "collections.map.keys": ["Prices", repeated.prices],
    "collections.map.nested": ["Groups", plain.groups],
    "named-types.record.defaults": ["Order", plain],
    "named-types.record.nested": ["Order", full],
    "-repeated": ["Order", repeated],
    "-empty-page": ["Page", plain.page],
    "named-types.generic.instantiation": ["Page", full.page],
    "named-types.variant.payload-free": ["Payment", Payment.Cash()],
    "named-types.variant.payload": ["Payment", Payment.Card("paid")],
    "-blue-card": ["Payment", Payment.Card("blue")],
    "optional-result.optional.missing": ["Note", null],
    "-empty-note": ["Note", ""],
    "optional-result.optional.present": ["Note", "found"],
    "optional-result.optional.nested": ["Buyers", [null, plain.buyer]],
    "optional-result.result.success": ["Outcome", { ok: true, value: "fine" }],
    "-low-error": ["Outcome", { ok: false, error: Level.Low }],
    "optional-result.result.error": ["Outcome", { ok: false, error: Level.High }],
    "-undone": ["Done", { ok: false, error: "undone" }],
    "optional-result.result.void-success": ["Done", { ok: true }],
    "-closed": ["Pages", { ok: false, error: "closed" }],
    "optional-result.result.nested": ["Pages", { ok: true, value: full.page }],
};

const orderCases = [
    "collections.array.empty",
    "collections.array.large",
    "collections.list.empty",
    "collections.list.large",
    "collections.list.duplicates",
    "collections.list.nested",
    "collections.set.empty",
    "collections.set.duplicates",
    "collections.map.empty",
    "collections.map.keys",
    "collections.map.nested",
    "named-types.record.nested",
    "named-types.record.defaults",
    "named-types.variant.payload",
    "named-types.variant.payload-free",
    "named-types.constant.value",
    "named-types.generic.instantiation",
];

// Calls every operation of a model partner from JavaScript and records each passed case. The JavaScript partner computes the expected answers.
export class JavaScriptModelConsumer {
    static async verify(partner, recorder) {
        const rules = new JavaScriptModelPartner();

        for (const [name, [type, value]] of Object.entries(cases)) {
            recorder.require(JavaScriptEquality.same(partner[`next${type}`](value), rules[`next${type}`](value)), name, "input-output");
            recorder.require(JavaScriptEquality.same(partner[`echo${type}`](value), value), name, "round-trip");
        }

        recorder.require(partner.addLimit(5) === LIMIT + 5, "named-types.constant.value", "input-output");
        recorder.require(partner.addLimit(-LIMIT) === 0, "named-types.constant.value", "round-trip");

        // The orders hold every collection and model as a field, and here they are the elements of a list.
        const same = JavaScriptEquality.same(partner.reversedOrders([repeated, plain, full]), [full, plain, repeated]);
        orderCases.forEach((name) => recorder.require(same, name, "record-and-collection"));
    }
}
