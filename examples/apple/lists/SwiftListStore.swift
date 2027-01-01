import PolyGlue
import ScalarLists

final class SwiftListStore: Store {
    func echo(input: Sample) throws -> Sample {
        input
    }

    func inspect(input: [Float]?) throws -> PolyGlueResult<[Float], [Bool]> {
        if let input {
            return .success(input)
        }

        return .failure([true, false, true])
    }

    func measure(input: [Double]) async throws -> [Double] {
        await Task.yield()
        return input
    }
}
