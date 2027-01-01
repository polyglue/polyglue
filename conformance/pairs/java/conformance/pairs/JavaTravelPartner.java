package conformance.pairs;

import conformance.hosts.Distance;
import conformance.hosts.Mark;
import conformance.rails.Gauge;
import conformance.rails.Rail;
import conformance.roads.Road;
import conformance.units.Span;
import conformance.units.Width;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;

/** The partner that Java implements for external types and the types of other modules. */
final class JavaTravelPartner implements TravelPartner {
    private Mark kept;

    @Override
    public Mark nextMark(Mark mark) {
        kept = follow(mark);
        return kept;
    }

    @Override
    public Mark keptMark() {
        return kept;
    }

    @Override
    public CompletableFuture<Mark> laterMark(Mark mark) {
        return CompletableFuture.supplyAsync(() -> follow(mark));
    }

    @Override
    public Mark wrongMark() {
        return new Mark("wrong", -1);
    }

    @Override
    public Distance twice(Distance length) {
        return new Distance(length.meters() * 2);
    }

    @Override
    public List<Distance> twiceAll(List<Span> spans, Distance extra) {
        List<Distance> answer = new ArrayList<>();

        for (Span span : spans) {
            answer.add(twice(span.length()));
        }

        answer.add(extra == null ? null : twice(extra));
        return answer;
    }

    @Override
    public Road widen(Road way) {
        return new Road(way.name() + "+", new Span(way.span().start(), twice(way.span().length())));
    }

    @Override
    public CompletableFuture<Gauge> wrongGauge(Gauge gauge) {
        return CompletableFuture.supplyAsync(() -> new Gauge(new Width(new Distance(-1))));
    }

    @Override
    public Span combine(Road way, Rail rail) {
        return new Span(way.span().start(), new Distance(way.span().length().meters() + rail.span().length().meters()));
    }

    @Override
    public Journey plan(Road way, Rail rail) {
        return new Journey(way, rail, new Distance(combine(way, rail).length().meters() + rail.gauge().meters()));
    }

    private static Mark follow(Mark mark) {
        return new Mark(mark.label() + "+", mark.weight() * 2);
    }
}
