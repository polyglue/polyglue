import Arrays
import PolyGlue

final class SwiftArrayStore: Store {
    func echo(input: Recording) throws -> Recording {
        input
    }

    func wide(input: [UInt64]) throws -> [UInt64] {
        input
    }

    func inspect(input: [Float]?) throws -> PolyGlueResult<[Float], [Bool]> {
        if let input {
            return .success(input)
        }

        return .failure([true, false])
    }

    func measure(label: String, readings: [Double]) async throws -> [Double] {
        precondition(label == "x")
        await Task.yield()
        return readings
    }
}
