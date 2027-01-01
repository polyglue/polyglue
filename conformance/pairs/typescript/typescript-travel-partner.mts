import { Journey, TravelPartner } from "../generated/js/pairs.mjs";
import { Gauge } from "../modules/rails/generated/js/rails.mjs";
import type { Rail } from "../modules/rails/generated/js/rails.mjs";
import { Road } from "../modules/roads/generated/js/roads.mjs";
import { Span, Width } from "../modules/units/generated/js/units.mjs";
import { Distance } from "../web/hosts/distance.mjs";
import { Mark } from "../web/hosts/mark.mjs";

import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// The partner that TypeScript implements for external types and the types of other modules.
export class TypeScriptTravelPartner extends TravelPartner {
    mark: Mark | null = null;

    nextMark(mark: Mark): Mark {
        this.mark = TypeScriptTravelPartner.follow(mark);
        return this.mark;
    }

    keptMark(): Mark {
        if (this.mark === null) {
            throw new Error("The TypeScript partner keeps no mark");
        }

        return this.mark;
    }

    async laterMark(mark: Mark): Promise<Mark> {
        await TypeScriptRecorder.pause(1);
        return TypeScriptTravelPartner.follow(mark);
    }

    wrongMark(): Mark {
        return new Mark("wrong", -1);
    }

    twice(length: Distance): Distance {
        return new Distance(length.meters * 2);
    }

    twiceAll(spans: ReadonlyArray<Span>, extra: Distance | null): ReadonlyArray<Distance | null> {
        return [...spans.map((span) => this.twice(span.length)), extra === null ? null : this.twice(extra)];
    }

    widen(way: Road): Road {
        return new Road(`${way.name}+`, new Span(way.span.start, this.twice(way.span.length)));
    }

    async wrongGauge(): Promise<Gauge> {
        await TypeScriptRecorder.pause(1);
        return new Gauge(new Width(new Distance(-1)));
    }

    combine(way: Road, rail: Rail): Span {
        return new Span(way.span.start, new Distance(way.span.length.meters + rail.span.length.meters));
    }

    plan(way: Road, rail: Rail): Journey {
        return new Journey(way, rail, new Distance(way.span.length.meters + rail.span.length.meters + rail.gauge.meters));
    }

    static follow(mark: Mark): Mark {
        return new Mark(`${mark.label}+`, mark.weight * 2);
    }
}
