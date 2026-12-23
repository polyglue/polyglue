import Hosts
import Pairs
import Rails
import Roads
import Units

/// Passes the classes of the app and the types of other modules to a partner from Swift and records each passed case.
struct SwiftTravelConsumer {
    let partner: any TravelPartner
    let recorder: SwiftRecorder

    func verify() async throws {
        try await verifyTypes()
        try verifyModules()
    }

    private func verifyTypes() async throws {
        try requireType(try partner.nextMark(mark: Mark(label: "pin", weight: 1.5)) == Mark(label: "pin+", weight: 3), "descriptor-resolution")
        let spans = [Span(start: "a", length: Distance(1)), Span(start: "b", length: Distance(2.5))]
        let all = try partner.twiceAll(spans: spans, extra: Distance(4)) == [Distance(2), Distance(5), Distance(8)]
        let some = try partner.twiceAll(spans: spans, extra: nil) == [Distance(2), Distance(5), nil]
        try requireType(all && some, "both-conversions")
        let sent = try SwiftRecorder.failure { _ = try partner.nextMark(mark: Mark(label: "pin", weight: -1)) }
        let received = try SwiftRecorder.failure { _ = try partner.wrongMark() }
        try requireType(try await rejectsRecords() && sent == .conversionFailed && received == .conversionFailed, "invalid-input")
        let later = try await partner.laterMark(mark: Mark(label: "late", weight: 2))
        try requireType(try partner.keptMark() == Mark(label: "pin+", weight: 3) && later == Mark(label: "late+", weight: 4), "lifetime")
        try requireType(try partner.twice(length: Distance(21.5)) == Distance(43), "separate-module-import")
    }

    // Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
    private func rejectsRecords() async throws -> Bool {
        let wrong = Road(name: "A1", span: Span(start: "north", length: Distance(-1)))
        let sent = try SwiftRecorder.failure { _ = try partner.widen(way: wrong) }
        let started = try await SwiftRecorder.failure { _ = try await partner.wrongGauge(gauge: gauge(-1)) }
        let received = try await SwiftRecorder.failure { _ = try await partner.wrongGauge(gauge: gauge(1)) }
        return [sent, started, received].allSatisfy { $0 == .conversionFailed }
    }

    private func verifyModules() throws {
        let way = Road(name: "A1", span: Span(start: "north", length: Distance(10)))
        let rail = Rail(gauge: Distance(1.5), span: Span(start: "south", length: Distance(3)))
        try requireModule(try partner.twiceAll(spans: [way.span, rail.span], extra: nil) == [Distance(20), Distance(6), nil], "imports")
        try requireModule(SwiftEquality.same(try partner.widen(way: way), Road(name: "A1+", span: Span(start: "north", length: Distance(20)))), "aliases")
        try requireModule(SwiftEquality.same(try partner.combine(way: way, rail: rail), Span(start: "north", length: Distance(13))), "independent-paths")
        try requireModule(SwiftEquality.same(try partner.plan(way: way, rail: rail), Journey(way: way, rail: rail, total: Distance(14.5))), "dependency-graph")
    }

    private func gauge(_ meters: Double) -> Gauge {
        Gauge(width: Width(length: Distance(meters)))
    }

    private func requireType(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "external-types.external.\(name)", "custom-type")
    }

    private func requireModule(_ condition: Bool, _ name: String) throws {
        try recorder.require(condition, "modules.module.\(name)", "input-output")
    }
}
