import Foundation
import Shapes

// Generated Swift records, variants and results are Hashable with the structural rule: every NaN equals every other NaN, +0 differs from -0, text compares by exact scalars and equal values hash alike.
@main
struct EqualityCheck {
    static func makeMeasures(weights: [Swift.Double] = [.nan, 2.5], samples: Swift.ContiguousArray<Swift.Float> = [.nan, -0.0], scores: [PolyGlueTextKey: Swift.Double] = ["x": .nan, "y": 1]) -> Measures {
        Measures(weights: weights, samples: samples, switches: [true], scores: scores)
    }

    static func makeOutcomes(outcome: PolyGlueResult<Point, Fault> = .success(Point(x: .nan, y: 0)), check: Swift.Result<Swift.Double, Tone> = .success(.nan), done: PolyGlueVoidResult<Fault> = .success) -> Outcomes {
        Outcomes(outcome: outcome, check: check, done: done)
    }

    static func scene(name: Swift.String = "hall", shapes: [Shape] = [.circle(.nan), .dot], access: Access = [.read], measures: Measures = makeMeasures(), outcomes: Outcomes = makeOutcomes()) throws -> Scene {
        let identifier = Foundation.UUID(uuid: (1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16))
        let moment = Moment(day: try PolyGlueDate(year: 2026, month: 12, day: 15), at: PolyGlueTimestamp(microseconds: 5), span: PolyGlueDuration(nanoseconds: 7), id: identifier)
        return Scene(name: name, tone: .warm, origin: Point(x: .nan, y: 1), points: [Point(x: 0, y: -0.0)], tags: ["a", "b"], shapes: shapes, blob: Foundation.Data([1, 2]), pair: PairInt32Double(first: 1, second: .nan), access: access, measures: measures, outcomes: outcomes, moment: moment)
    }

    static func require(_ condition: Swift.Bool, _ message: Swift.String) {
        guard condition else {
            fatalError("Swift record equality failed: \(message)")
        }
    }

    static func main() throws {
        require(Point(x: .nan, y: 0) == Point(x: -.nan, y: 0), "NaN equals NaN")
        require(Point(x: 0, y: 0) != Point(x: -0.0, y: 0), "+0 differs from -0")
        require(Point(x: 1, y: .nan).hashValue == Point(x: 1, y: -.nan).hashValue, "NaNs hash alike")
        try require(scene() == scene(), "a scene equals its copy")
        try require(scene().hashValue == scene().hashValue, "equal scenes hash alike")
        try require(Swift.Set([scene(), scene()]).count == 1, "a set keeps one of two equal scenes")
        try require(scene(name: "caf\u{E9}") != scene(name: "cafe\u{301}"), "composed and decomposed text differ")
        try require(scene(measures: makeMeasures(weights: [.nan, 2.25])) != scene(), "list contents compare")
        try require(scene(measures: makeMeasures(samples: [.nan, 0])) != scene(), "fixed arrays compare with the float rule")
        try require(scene(measures: makeMeasures(scores: ["x": .nan, "y": -1])) != scene(), "map values compare")
        try require(scene(measures: makeMeasures(scores: ["y": 1, "x": .nan])).hashValue == scene().hashValue, "map hashes ignore entry order")
        try require(scene(shapes: [.circle(.nan), .polygon([])]) != scene(), "variant cases compare")
        try require(scene(access: [.read, .write]) != scene(), "flags compare")
        try require(scene(outcomes: makeOutcomes(outcome: .failure(Fault(code: 3)))) != scene(), "result branches compare")
        try require(scene(outcomes: makeOutcomes(check: .success(0))) != scene(), "an enum error result compares its success")
        try require(scene(outcomes: makeOutcomes(check: .failure(.cool))) != scene(), "an enum error result compares its branch")
        try require(scene(outcomes: makeOutcomes(done: .failure(Fault(code: 1)))) != scene(), "a void result compares its branch")
        let voucher = Voucher(code: "spring")
        let defaults = try Voucher(code: "spring", day: PolyGlueDate(year: 2028, month: 2, day: 29), opens: PolyGlueTimestamp(microseconds: -1), lasts: PolyGlueDuration(.seconds(5400)), stamp: Foundation.Data([0, 127, 255]), expires: PolyGlueTimestamp(microseconds: 253_402_300_799_999_999), grace: PolyGlueDuration(nanoseconds: .min), seal: Foundation.Data([1, 2]))
        require(voucher == defaults, "A voucher takes the exact defaults of its dates, times and bytes")
        print("Swift record equality passed")
    }
}
