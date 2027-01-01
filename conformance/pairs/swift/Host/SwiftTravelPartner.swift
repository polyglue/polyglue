import Hosts
import Pairs
import Rails
import Roads
import Synchronization
import Units

/// The partner that Swift implements for external types and the types of other modules.
final class SwiftTravelPartner: TravelPartner {
    private let kept = Mutex<Mark?>(nil)

    func nextMark(mark: Mark) -> Mark {
        let next = follow(mark)
        kept.withLock { $0 = next }
        return next
    }

    func keptMark() throws -> Mark {
        guard let mark = kept.withLock({ $0 }) else {
            throw SwiftPairError("The Swift partner keeps no mark")
        }

        return mark
    }

    func laterMark(mark: Mark) async throws -> Mark {
        try await Task.sleep(for: .milliseconds(1))
        return follow(mark)
    }

    func wrongMark() -> Mark {
        Mark(label: "wrong", weight: -1)
    }

    func twice(length: Distance) -> Distance {
        Distance(length.meters * 2)
    }

    func twiceAll(spans: [Span], extra: Distance?) -> [Distance?] {
        spans.map { twice(length: $0.length) } + [extra.map(twice)]
    }

    func widen(way: Road) -> Road {
        Road(name: way.name + "+", span: Span(start: way.span.start, length: twice(length: way.span.length)))
    }

    func wrongGauge(gauge: Gauge) async throws -> Gauge {
        try await Task.sleep(for: .milliseconds(1))
        return Gauge(width: Width(length: Distance(-1)))
    }

    func combine(way: Road, rail: Rail) -> Span {
        Span(start: way.span.start, length: Distance(way.span.length.meters + rail.span.length.meters))
    }

    func plan(way: Road, rail: Rail) -> Journey {
        Journey(way: way, rail: rail, total: Distance(combine(way: way, rail: rail).length.meters + rail.gauge.meters))
    }

    private func follow(_ mark: Mark) -> Mark {
        Mark(label: mark.label + "+", weight: mark.weight * 2)
    }
}
