import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Journey } from "../generated/js/pairs.mjs";
import type { TravelPartner } from "../generated/js/pairs.mjs";
import { Gauge, Rail } from "../modules/rails/generated/js/rails.mjs";
import { Road } from "../modules/roads/generated/js/roads.mjs";
import { Span, Width } from "../modules/units/generated/js/units.mjs";
import { Distance } from "../web/hosts/distance.mjs";
import { Mark } from "../web/hosts/mark.mjs";

import { TypeScriptEquality } from "./typescript-equality.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// Passes the classes of the app and the types of other modules to a partner from TypeScript and records each passed case.
export class TypeScriptTravelConsumer {
    readonly partner: TravelPartner;
    readonly recorder: TypeScriptRecorder;

    constructor(partner: TravelPartner, recorder: TypeScriptRecorder) {
        this.partner = partner;
        this.recorder = recorder;
    }

    async verify(): Promise<void> {
        await this.verifyTypes();
        this.verifyModules();
    }

    async verifyTypes(): Promise<void> {
        const partner = this.partner;
        this.requireType(partner.nextMark(new Mark("pin", 1.5)).equals(new Mark("pin+", 3)), "descriptor-resolution");
        const spans = [new Span("a", new Distance(1)), new Span("b", new Distance(2.5))];
        const known = [new Distance(2), new Distance(5)];
        const all = TypeScriptEquality.same(partner.twiceAll(spans, new Distance(4)), [...known, new Distance(8)]);
        const some = TypeScriptEquality.same(partner.twiceAll(spans, null), [...known, null]);
        this.requireType(all && some, "both-conversions");
        const sent = TypeScriptRecorder.failure(() => partner.nextMark(new Mark("pin", -1)));
        const received = TypeScriptRecorder.failure(() => partner.wrongMark());
        this.requireType((await this.rejectsRecords()) && sent === PolyGlueStatus.ConversionFailed && received === PolyGlueStatus.ConversionFailed, "invalid-input");
        const later = partner.laterMark(new Mark("late", 2));
        const kept = partner.keptMark().equals(new Mark("pin+", 3));
        this.requireType(kept && (await later).equals(new Mark("late+", 4)), "lifetime");
        this.requireType(partner.twice(new Distance(21.5)).equals(new Distance(43)), "separate-module-import");
    }

    // Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
    async rejectsRecords(): Promise<boolean> {
        const wrong = new Road("A1", new Span("north", new Distance(-1)));
        const sent = TypeScriptRecorder.failure(() => this.partner.widen(wrong));
        const argument = await TypeScriptRecorder.asyncFailure(this.partner.wrongGauge(new Gauge(new Width(new Distance(-1)))));
        const result = await TypeScriptRecorder.asyncFailure(this.partner.wrongGauge(new Gauge(new Width(new Distance(1)))));
        return [sent, argument, result].every((status) => status === PolyGlueStatus.ConversionFailed);
    }

    verifyModules(): void {
        const partner = this.partner;
        const way = new Road("A1", new Span("north", new Distance(10)));
        const rail = new Rail(new Distance(1.5), new Span("south", new Distance(3)));
        const lengths = partner.twiceAll([way.span, rail.span], null);
        this.requireModule(TypeScriptEquality.same(lengths, [new Distance(20), new Distance(6), null]), "imports");
        this.requireModule(TypeScriptEquality.same(partner.widen(way), new Road("A1+", new Span("north", new Distance(20)))), "aliases");
        this.requireModule(TypeScriptEquality.same(partner.combine(way, rail), new Span("north", new Distance(13))), "independent-paths");
        this.requireModule(TypeScriptEquality.same(partner.plan(way, rail), new Journey(way, rail, new Distance(14.5))), "dependency-graph");
    }

    requireType(condition: boolean, name: string): void {
        this.recorder.require(condition, `external-types.external.${name}`, "custom-type");
    }

    requireModule(condition: boolean, name: string): void {
        this.recorder.require(condition, `modules.module.${name}`, "input-output");
    }
}
