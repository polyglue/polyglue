package conformance.pairs.kotlin

import conformance.hosts.Distance
import conformance.hosts.Mark
import conformance.pairs.Journey
import conformance.rails.Gauge
import conformance.rails.Rail
import conformance.roads.Road
import conformance.units.Span
import conformance.units.Width
import kotlinx.coroutines.delay

/** The partner that Kotlin implements for external types and the types of other modules. */
internal class KotlinTravelPartner : TravelPartner {
    private var kept: Mark? = null

    override fun nextMark(mark: Mark): Mark = follow(mark).also { kept = it }

    override fun keptMark(): Mark = checkNotNull(kept)

    override suspend fun laterMark(mark: Mark): Mark {
        delay(1)
        return follow(mark)
    }

    override fun wrongMark(): Mark = Mark("wrong", -1.0)

    override fun twice(length: Distance): Distance = Distance(length.meters() * 2)

    override fun twiceAll(spans: List<Span>, extra: Distance?): List<Distance?> = spans.map { twice(it.length()) } + extra?.let(::twice)

    override fun widen(way: Road): Road = Road(way.name() + "+", Span(way.span().start(), twice(way.span().length())))

    override suspend fun wrongGauge(gauge: Gauge): Gauge {
        delay(1)
        return Gauge(Width(Distance(-1.0)))
    }

    override fun combine(way: Road, rail: Rail): Span = Span(way.span().start(), Distance(way.span().length().meters() + rail.span().length().meters()))

    override fun plan(way: Road, rail: Rail): Journey = Journey(way, rail, Distance(combine(way, rail).length().meters() + rail.gauge().meters()))

    private fun follow(mark: Mark): Mark = Mark(mark.label() + "+", mark.weight() * 2)
}
