import { LIMIT, Level, Payment } from "../generated/js/pairs.mjs";
import type { Buyer, ModelPartner } from "../generated/js/pairs.mjs";

import { TypeScriptEquality } from "./typescript-equality.mjs";
import { TypeScriptModelPartner } from "./typescript-model-partner.mjs";
import type { Done, Outcome, Pages } from "./typescript-model-partner.mjs";
import { TypeScriptOrders } from "./typescript-orders.mjs";
import type { TypeScriptRecorder } from "./typescript-recorder.mjs";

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

// Calls every operation of a model partner from TypeScript and records each passed case. The TypeScript partner computes the expected answers.
export class TypeScriptModelConsumer {
    readonly partner: ModelPartner;
    readonly recorder: TypeScriptRecorder;
    readonly rules = new TypeScriptModelPartner();

    constructor(partner: ModelPartner, recorder: TypeScriptRecorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    verify(): void {
        this.verifyFields();
        this.verifyVariantsAndConstant();
        this.verifyOrders();
        this.verifyOptionalsAndResults();
    }

    private verifyFields(): void {
        const { plain, full, repeated } = TypeScriptOrders;
        this.run("collections.array.empty", plain.counts, (partner, value) => partner.nextCounts(value), (partner, value) => partner.echoCounts(value));
        this.run("collections.array.large", full.counts, (partner, value) => partner.nextCounts(value), (partner, value) => partner.echoCounts(value));
        this.run("collections.list.empty", plain.names, (partner, value) => partner.nextNames(value), (partner, value) => partner.echoNames(value));
        this.run("collections.list.large", full.names, (partner, value) => partner.nextNames(value), (partner, value) => partner.echoNames(value));
        this.run("collections.list.duplicates", repeated.names, (partner, value) => partner.nextNames(value), (partner, value) => partner.echoNames(value));
        this.run("collections.list.nested", plain.rows, (partner, value) => partner.nextRows(value), (partner, value) => partner.echoRows(value));
        this.run("collections.set.empty", plain.tags, (partner, value) => partner.nextTags(value), (partner, value) => partner.echoTags(value));
        this.run("collections.set.duplicates", repeated.tags, (partner, value) => partner.nextTags(value), (partner, value) => partner.echoTags(value));
        this.run("collections.map.empty", plain.prices, (partner, value) => partner.nextPrices(value), (partner, value) => partner.echoPrices(value));
        this.run("collections.map.keys", repeated.prices, (partner, value) => partner.nextPrices(value), (partner, value) => partner.echoPrices(value));
        this.run("collections.map.nested", plain.groups, (partner, value) => partner.nextGroups(value), (partner, value) => partner.echoGroups(value));
        this.run("named-types.record.defaults", plain, (partner, value) => partner.nextOrder(value), (partner, value) => partner.echoOrder(value));
        this.run("named-types.record.nested", full, (partner, value) => partner.nextOrder(value), (partner, value) => partner.echoOrder(value));
        this.run("", repeated, (partner, value) => partner.nextOrder(value), (partner, value) => partner.echoOrder(value));
        this.run("", plain.page, (partner, value) => partner.nextPage(value), (partner, value) => partner.echoPage(value));
        this.run("named-types.generic.instantiation", full.page, (partner, value) => partner.nextPage(value), (partner, value) => partner.echoPage(value));
    }

    private verifyVariantsAndConstant(): void {
        this.run<Payment>("named-types.variant.payload-free", Payment.Cash(), (partner, value) => partner.nextPayment(value), (partner, value) => partner.echoPayment(value));
        this.run<Payment>("named-types.variant.payload", Payment.Card("paid"), (partner, value) => partner.nextPayment(value), (partner, value) => partner.echoPayment(value));
        this.run<Payment>("", Payment.Card("blue"), (partner, value) => partner.nextPayment(value), (partner, value) => partner.echoPayment(value));
        this.recorder.require(this.partner.addLimit(1) === LIMIT + 1, "named-types.constant.value", "input-output");
        this.recorder.require(this.partner.addLimit(-LIMIT) === 0, "named-types.constant.value", "round-trip");
    }

    // The orders hold every collection and model as a field, and here they are the elements of a list.
    private verifyOrders(): void {
        const { plain, full, repeated } = TypeScriptOrders;
        const same = TypeScriptEquality.same(this.partner.reversedOrders([plain, full, repeated]), [repeated, full, plain]);

        for (const name of orderCases) {
            this.recorder.require(same, name, "record-and-collection");
        }
    }

    private verifyOptionalsAndResults(): void {
        const { plain, full } = TypeScriptOrders;
        this.run<string | null>("optional-result.optional.missing", null, (partner, value) => partner.nextNote(value), (partner, value) => partner.echoNote(value));
        this.run<string | null>("", "", (partner, value) => partner.nextNote(value), (partner, value) => partner.echoNote(value));
        this.run<string | null>("optional-result.optional.present", "found", (partner, value) => partner.nextNote(value), (partner, value) => partner.echoNote(value));
        this.run<ReadonlyArray<Buyer | null>>("optional-result.optional.nested", [null, plain.buyer], (partner, value) => partner.nextBuyers(value), (partner, value) => partner.echoBuyers(value));
        this.run<Outcome>("optional-result.result.success", { ok: true, value: "fine" }, (partner, value) => partner.nextOutcome(value), (partner, value) => partner.echoOutcome(value));
        this.run<Outcome>("", { ok: false, error: Level.Low }, (partner, value) => partner.nextOutcome(value), (partner, value) => partner.echoOutcome(value));
        this.run<Outcome>("optional-result.result.error", { ok: false, error: Level.High }, (partner, value) => partner.nextOutcome(value), (partner, value) => partner.echoOutcome(value));
        this.run<Done>("", { ok: false, error: "undone" }, (partner, value) => partner.nextDone(value), (partner, value) => partner.echoDone(value));
        this.run<Done>("optional-result.result.void-success", { ok: true }, (partner, value) => partner.nextDone(value), (partner, value) => partner.echoDone(value));
        this.run<Pages>("", { ok: false, error: "closed" }, (partner, value) => partner.nextPages(value), (partner, value) => partner.echoPages(value));
        this.run<Pages>("optional-result.result.nested", { ok: true, value: full.page }, (partner, value) => partner.nextPages(value), (partner, value) => partner.echoPages(value));
    }

    private run<T>(name: string, value: T, next: (partner: ModelPartner, value: T) => T, echo: (partner: ModelPartner, value: T) => T): void {
        this.recorder.require(TypeScriptEquality.same(next(this.partner, value), next(this.rules, value)), name, "input-output");
        this.recorder.require(TypeScriptEquality.same(echo(this.partner, value), value), name, "round-trip");
    }
}
