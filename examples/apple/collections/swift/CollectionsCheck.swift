import Collections
import Foundation
import PolyGlue
import Synchronization

final class SwiftViewer: Viewer, Sendable {
    let shapes = Mutex<[String]>([])

    func heard(shape: Shape) throws -> Int32 {
        shapes.withLock { $0.append(shape.name) }
        return Int32(shape.points.count * 10 + shape.tags.count)
    }
}

@main
struct CollectionsCheck {
    // Constants, lists of enums and flags, lists of records, nested lists and lists of viewers cross between Swift and C++ in both directions.
    static func main() async throws {
        try checkConstants()

        let canvas = try Canvas.create()
        try checkNominalLists(canvas)
        try checkRecordLists(canvas)
        try checkViewers(canvas)

        let later = try await Archive.shared().later(count: 2)
        precondition(later.map(\.name) == ["shape0", "shape1"] && later[1].grants == [[.read, .remote], .write])
        print("Swift collections passed")
    }

    static func checkConstants() throws {
        precondition(maxItems == 128 && alias == maxItems)
        precondition(smallest == Int64.min && largest == UInt64.max && tiny == Int8.min && enabled)
        precondition(ratio.bitPattern == (0.1 as Double).bitPattern)
        precondition(negativeZero.bitPattern == Float(bitPattern: 0x8000_0000).bitPattern)
        precondition(greeting == "Olá \"PolyGlue\" ??=" && empty.isEmpty)
        precondition(defaultAvailability == .active && writeSharing == .write)
        precondition(primes == [2, 3, 5, 7] && nothing.isEmpty && labels == ["a", "", "ç"] && availabilities == [.pending, .active])
        precondition(weights.map(\.bitPattern) == [0.5, -0.0, 1e308].map { (value: Double) in value.bitPattern })
        precondition(signature == Data([80, 0, 255]) && header == Data([0, 255]))
        precondition(retries == 3 && silence == nil && floor == Int64.min)

        // A constant is a value, so changing a copy leaves the shared constant intact.
        var copy = primes
        copy.append(11)
        precondition(primes == [2, 3, 5, 7])
    }

    static func checkNominalLists(_ canvas: Canvas) throws {
        let reversed = try canvas.availabilities(input: [.pending, .active, .active])
        let none = try canvas.availabilities(input: [])
        let granted = try canvas.grants(input: [.write, [.remote]])
        precondition(reversed == [.active, .active, .pending] && none.isEmpty)
        precondition(granted == [[.read, .write], [.read, .remote]])
        try expect(.invalidArgument) { _ = try canvas.grants(input: [Sharing(rawValue: 4)]) }

        // An undeclared element is rejected on the way in as an invalid argument and on the way back as an invalid descriptor.
        try expect(.invalidDescriptor) { _ = try canvas.invalidAvailabilities() }
    }

    static func checkRecordLists(_ canvas: Canvas) throws {
        let sum = try canvas.total(points: [Point(x: 1, y: 2), Point(x: 3, y: 4), Point(x: -10, y: 0)])
        let emptySum = try canvas.total(points: [])
        precondition(sum == 0 && emptySum == 0)

        let tags = try canvas.relabel(tags: [Tag(label: "a", weight: 1), Tag(label: "", weight: 2)])
        precondition(tags.map(\.label) == ["a!", "!"] && tags.map(\.weight) == [2, 4])
        try expect(.invalidDescriptor) { _ = try canvas.relabel(tags: [Tag(label: "ok", weight: 1), Tag(label: "bad", weight: 2), Tag(label: "later", weight: 3)]) }

        let shapes = try canvas.shapes(count: 3)
        precondition(shapes.map(\.name) == ["shape0", "shape1", "shape2"])
        precondition(shapes[2].points.map(\.y) == [2, 4] && shapes[2].tags[0].weight == 2 && shapes[2].availabilities == [.pending, .active])
        precondition(shapes[0].grants == nil && shapes[1].grants == [[.read, .remote], .write])

        let shape = Shape(name: "ç", points: [Point(x: 7, y: 8)], tags: [Tag(label: "x", weight: 9), Tag(label: "", weight: 0)], availabilities: [.active], grants: [])
        let echoed = try canvas.echo(shape: shape)
        precondition(echoed.name == "ç" && echoed.points.map(\.x) == [7] && echoed.tags.map(\.label) == ["x", ""] && echoed.availabilities == [.active] && echoed.grants == [])

        let grid = try canvas.grid(rounds: [[1, 2], [], [3]], names: ["a", nil, "", nil])
        precondition(grid.map { $0.map(\.x) } == [[1, 2], [], [3], [4]] && grid[3][0].y == 2)
    }

    static func checkViewers(_ canvas: Canvas) throws {
        let swiftViewer = SwiftViewer()
        let cppViewers = try canvas.viewers(count: 2)
        precondition(cppViewers.count == 2)

        let shape = Shape(name: "heard", points: [Point(x: 1, y: 1), Point(x: 2, y: 2)], tags: [Tag(label: "t", weight: 1)], availabilities: [])
        let answer = try cppViewers[1].heard(shape: shape)
        precondition(answer == 2002)

        // C++ calls the Swift viewer and the C++ viewers it received in one list.
        let total = try canvas.notify(viewers: [swiftViewer, cppViewers[0], swiftViewer], shape: shape)
        precondition(total == 21 + 1002 + 21)
        precondition(swiftViewer.shapes.withLock { $0 } == ["heard", "heard"])
        let nobody = try canvas.notify(viewers: [], shape: shape)
        precondition(nobody == 0)
    }

    static func expect(_ status: PolyGlueStatus, _ body: () throws -> Void) throws {
        do {
            try body()
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == status, "expected \(status), got \(error.status)")
            return
        }

        preconditionFailure("expected \(status)")
    }
}
