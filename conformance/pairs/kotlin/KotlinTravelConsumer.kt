package conformance.pairs.kotlin

import conformance.hosts.Distance
import conformance.hosts.Mark
import conformance.pairs.Journey
import conformance.rails.Gauge
import conformance.rails.Rail
import conformance.roads.Road
import conformance.units.Span
import conformance.units.Width
import kotlinx.coroutines.runBlocking
import polyglue.support.PolyGlueStatus

/** Passes the classes of the app and the types of other modules to a partner from Kotlin and records each passed case. */
internal class KotlinTravelConsumer(private val partner: TravelPartner, provider: String) {
    private val recorder = KotlinRecorder(provider)

    fun verify() {
        verifyTypes()
        verifyModules()
    }

    private fun verifyTypes() {
        requireType(partner.nextMark(Mark("pin", 1.5)) == Mark("pin+", 3.0), "descriptor-resolution")
        val spans = listOf(Span("a", Distance(1.0)), Span("b", Distance(2.5)))
        val all = partner.twiceAll(spans, Distance(4.0)) == listOf(Distance(2.0), Distance(5.0), Distance(8.0))
        val some = partner.twiceAll(spans, null) == listOf(Distance(2.0), Distance(5.0), null)
        requireType(all && some, "both-conversions")
        val sent = recorder.failure { partner.nextMark(Mark("pin", -1.0)) }
        val received = recorder.failure { partner.wrongMark() }
        requireType(sent == PolyGlueStatus.ConversionFailed && received == PolyGlueStatus.ConversionFailed && rejectsRecords(), "invalid-input")
        val later = runBlocking { partner.laterMark(Mark("late", 2.0)) }
        requireType(partner.keptMark() == Mark("pin+", 3.0) && later == Mark("late+", 4.0), "lifetime")
        requireType(partner.twice(Distance(21.5)) == Distance(43.0), "separate-module-import")
    }

    /** Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result. */
    private fun rejectsRecords(): Boolean {
        val wrong = Road("A1", Span("north", Distance(-1.0)))
        val sent = recorder.failure { partner.widen(wrong) }
        val started = recorder.failure { runBlocking { partner.wrongGauge(Gauge(Width(Distance(-1.0)))) } }
        val received = recorder.failure { runBlocking { partner.wrongGauge(Gauge(Width(Distance(1.0)))) } }
        return listOf(sent, started, received).all { it == PolyGlueStatus.ConversionFailed }
    }

    private fun verifyModules() {
        val way = Road("A1", Span("north", Distance(10.0)))
        val rail = Rail(Distance(1.5), Span("south", Distance(3.0)))
        requireModule(partner.twiceAll(listOf(way.span(), rail.span()), null) == listOf(Distance(20.0), Distance(6.0), null), "imports")
        requireModule(partner.widen(way) == Road("A1+", Span("north", Distance(20.0))), "aliases")
        requireModule(partner.combine(way, rail) == Span("north", Distance(13.0)), "independent-paths")
        requireModule(partner.plan(way, rail) == Journey(way, rail, Distance(14.5)), "dependency-graph")
    }

    private fun requireType(condition: Boolean, name: String) = recorder.require(condition, "external-types.external.$name", "custom-type")

    private fun requireModule(condition: Boolean, name: String) = recorder.require(condition, "modules.module.$name", "input-output")
}
