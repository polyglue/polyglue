package conformance.pairs;

import conformance.hosts.Distance;
import conformance.hosts.Mark;
import conformance.rails.Gauge;
import conformance.rails.Rail;
import conformance.roads.Road;
import conformance.units.Span;
import conformance.units.Width;
import java.util.Arrays;
import java.util.List;
import polyglue.support.PolyGlueStatus;

/** Passes the classes of the app and the types of other modules to a partner from Java and records each passed case. */
final class JavaTravelConsumer {
    private final TravelPartner partner;
    private final JavaRecorder recorder;

    JavaTravelConsumer(TravelPartner partner, String provider) {
        this.partner = partner;
        recorder = new JavaRecorder(provider);
    }

    void verify() {
        verifyTypes();
        verifyModules();
    }

    private void verifyTypes() {
        requireType(partner.nextMark(new Mark("pin", 1.5)).equals(new Mark("pin+", 3)), "descriptor-resolution");
        List<Span> spans = List.of(new Span("a", new Distance(1)), new Span("b", new Distance(2.5)));
        boolean all = partner.twiceAll(spans, new Distance(4)).equals(List.of(new Distance(2), new Distance(5), new Distance(8)));
        boolean some = partner.twiceAll(spans, null).equals(Arrays.asList(new Distance(2), new Distance(5), null));
        requireType(all && some, "both-conversions");
        PolyGlueStatus sent = JavaRecorder.failure(() -> partner.nextMark(new Mark("pin", -1)));
        PolyGlueStatus received = JavaRecorder.failure(partner::wrongMark);
        requireType(sent == PolyGlueStatus.ConversionFailed && received == PolyGlueStatus.ConversionFailed && rejectsRecords(), "invalid-input");
        requireType(partner.keptMark().equals(new Mark("pin+", 3)) && partner.laterMark(new Mark("late", 2)).join().equals(new Mark("late+", 4)), "lifetime");
        requireType(partner.twice(new Distance(21.5)).equals(new Distance(43)), "separate-module-import");
    }

    /** Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result. Java rejects the argument before the future exists. */
    private boolean rejectsRecords() {
        Road wrong = new Road("A1", new Span("north", new Distance(-1)));
        PolyGlueStatus sent = JavaRecorder.failure(() -> partner.widen(wrong));
        PolyGlueStatus started = JavaRecorder.failure(() -> partner.wrongGauge(new Gauge(new Width(new Distance(-1)))));
        PolyGlueStatus received = JavaRecorder.failure(partner.wrongGauge(new Gauge(new Width(new Distance(1)))));
        return sent == PolyGlueStatus.ConversionFailed && started == PolyGlueStatus.ConversionFailed && received == PolyGlueStatus.ConversionFailed;
    }

    private void verifyModules() {
        Road way = new Road("A1", new Span("north", new Distance(10)));
        Rail rail = new Rail(new Distance(1.5), new Span("south", new Distance(3)));
        requireModule(partner.twiceAll(List.of(way.span(), rail.span()), null).equals(Arrays.asList(new Distance(20), new Distance(6), null)), "imports");
        requireModule(partner.widen(way).equals(new Road("A1+", new Span("north", new Distance(20)))), "aliases");
        requireModule(partner.combine(way, rail).equals(new Span("north", new Distance(13))), "independent-paths");
        requireModule(partner.plan(way, rail).equals(new Journey(way, rail, new Distance(14.5))), "dependency-graph");
    }

    private void requireType(boolean condition, String name) {
        recorder.require(condition, "external-types.external." + name, "custom-type");
    }

    private void requireModule(boolean condition, String name) {
        recorder.require(condition, "modules.module." + name, "input-output");
    }
}
