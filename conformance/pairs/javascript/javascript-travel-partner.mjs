import { Journey } from "../generated/js/pairs.mjs";
import { Gauge } from "../modules/rails/generated/js/rails.mjs";
import { Road } from "../modules/roads/generated/js/roads.mjs";
import { Span, Width } from "../modules/units/generated/js/units.mjs";
import { Distance } from "../web/hosts/distance.mjs";
import { Mark } from "../web/hosts/mark.mjs";

import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// The partner that JavaScript implements for external types and the types of other modules.
export class JavaScriptTravelPartner {
    #mark = null;

    nextMark({ label, weight }) {
        return (this.#mark = new Mark(label + "+", weight + weight));
    }

    keptMark() {
        return this.#mark;
    }

    async laterMark({ label, weight }) {
        await JavaScriptRecorder.turn();
        return new Mark(label + "+", weight + weight);
    }

    wrongMark() {
        return new Mark("wrong", -2);
    }

    twice({ meters }) {
        return new Distance(meters + meters);
    }

    twiceAll(spans, extra) {
        return [...spans.map(({ length }) => length), extra].map((length) => length && this.twice(length));
    }

    widen({ name, span }) {
        return new Road(name + "+", new Span(span.start, this.twice(span.length)));
    }

    async wrongGauge() {
        await JavaScriptRecorder.turn();
        return new Gauge(new Width(new Distance(-2)));
    }

    combine({ span }, rail) {
        return new Span(span.start, JavaScriptTravelPartner.#total(span.length, rail.span.length));
    }

    plan(way, rail) {
        return new Journey(way, rail, JavaScriptTravelPartner.#total(way.span.length, rail.span.length, rail.gauge));
    }

    static #total(...lengths) {
        return new Distance(lengths.reduce((total, { meters }) => total + meters, 0));
    }
}
