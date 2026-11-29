import ArrayBindings

final class SwiftArrayStore: Store {
    func echo(input: Packet) throws -> Packet {
        input
    }

    func wide(input: ContiguousArray<UInt64>) throws -> ContiguousArray<UInt64> {
        input
    }

    func inspect(input: ContiguousArray<Float>?) throws -> PolyGlueResult<ContiguousArray<Float>, ContiguousArray<Bool>> {
        if let input {
            return .success(input)
        }

        return .failure([true, false])
    }

    func measure(label: String, readings: ContiguousArray<Double>) async throws -> ContiguousArray<Double> {
        precondition(label == "x")
        await Task.yield()
        return readings
    }
}
