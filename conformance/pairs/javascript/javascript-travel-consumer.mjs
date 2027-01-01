import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Journey } from "../generated/js/pairs.mjs";
import { Gauge, Rail } from "../modules/rails/generated/js/rails.mjs";
import { Road } from "../modules/roads/generated/js/roads.mjs";
import { Span, Width } from "../modules/units/generated/js/units.mjs";
import { Distance } from "../web/hosts/distance.mjs";
import { Mark } from "../web/hosts/mark.mjs";

import { JavaScriptEquality } from "./javascript-equality.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

const span = (start, meters) => new Span(start, new Distance(meters));
const gauge = (meters) => new Gauge(new Width(new Distance(meters)));
const distances = (...meters) => meters.map((value) => (value === null ? null : new Distance(value)));
// A record that holds a class of the app has no equals, so its type and its content are compared here.
const matches = (value, expected) => value.constructor === expected.constructor && JSON.stringify(value) === JSON.stringify(expected);

// Passes the classes of the app and the types of other modules to a partner from JavaScript and records each passed case.
export class JavaScriptTravelConsumer {
    constructor(partner, recorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify() {
        await this.verifyTypes();
        this.verifyModules();
    }

    async verifyTypes() {
        const { partner } = this;
        const next = partner.nextMark(new Mark("flag", 0.25));
        this.requireType(next instanceof Mark && next.label === "flag+" && next.weight === 0.5, "descriptor-resolution");
        const spans = [span("a", 0.5), span("b", 6)];
        const all = JavaScriptEquality.same(partner.twiceAll(spans, new Distance(8)), distances(1, 12, 16));
        this.requireType(all && JavaScriptEquality.same(partner.twiceAll(spans, null), distances(1, 12, null)), "both-conversions");

        // An adapter rejects these marks and the distances inside records of other modules, in calls and in async arguments and results.
        const wrong = [() => partner.nextMark(new Mark("flag", -0.25)), () => partner.wrongMark(), () => partner.widen(new Road("B2", span("east", -4))), () => partner.wrongGauge(gauge(-4)), () => partner.wrongGauge(gauge(4))];
        const statuses = await Promise.all(wrong.map(JavaScriptRecorder.failure));
        this.requireType(statuses.every((status) => status === PolyGlueStatus.ConversionFailed), "invalid-input");

        const later = await partner.laterMark(new Mark("late", 3));
        const kept = partner.keptMark();
        this.requireType(kept.equals(next) && later.equals(new Mark("late+", 6)), "lifetime");
        this.requireType(partner.twice(new Distance(0.75)).meters === 1.5, "separate-module-import");
    }

    verifyModules() {
        const { partner } = this;
        const way = new Road("B2", span("east", 20));
        const rail = new Rail(new Distance(1.25), span("west", 5));
        this.requireModule(JavaScriptEquality.same(partner.twiceAll([rail.span, way.span], null), distances(10, 40, null)), "imports");
        this.requireModule(matches(partner.widen(way), new Road("B2+", span("east", 40))), "aliases");
        this.requireModule(matches(partner.combine(way, rail), span("east", 25)), "independent-paths");
        this.requireModule(matches(partner.plan(way, rail), new Journey(way, rail, new Distance(26.25))), "dependency-graph");
    }

    requireType(condition, name) {
        this.recorder.require(condition, "external-types.external." + name, "custom-type");
    }

    requireModule(condition, name) {
        this.recorder.require(condition, "modules.module." + name, "input-output");
    }
}
