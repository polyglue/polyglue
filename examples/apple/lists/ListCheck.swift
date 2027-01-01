import Dispatch
import PolyGlue
import ScalarLists

@main
enum ListCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift scalar lists passed")
    }

    private static func verifyNativeProvider() async throws {
        try ListFixture.setService()
        let store = try ServiceRegistry.get(Store.self)

        let defaults = try store.echo(input: Sample())
        precondition(defaults.maxima == [UInt64.max, 9_007_199_254_740_993])
        precondition(defaults.switches == [true, false, true] && defaults.readings == nil && defaults.reference == nil)

        var input: [Float] = [-0.0, .infinity, .nan]
        let received = try store.echo(input: Sample(readings: input, reference: [2.5]))
        input[0] = 4
        precondition(received.readings?.first?.bitPattern == 0x80000000 && received.readings?[1] == .infinity)
        precondition(received.readings?[2].isNaN == true && received.reference == [2.5])
        let empty = try store.echo(input: Sample(switches: [], readings: []))
        precondition(empty.switches.isEmpty && empty.readings?.isEmpty == true)

        let numbers = try await store.measure(input: [-0.0, 1.5, 1.5])
        precondition(numbers.count == 3 && numbers[0].bitPattern == 0x8000000000000000 && numbers[1] == numbers[2])
        let inspected = try store.inspect(input: [-0.0])
        let absent = try store.inspect(input: nil)
        guard case .success(let list) = inspected, list.first?.bitPattern == 0x80000000, case .failure([true, false, true]) = absent else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(Store.self, SwiftListStore())
        let passed = try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Bool, any Error>) in
            DispatchQueue.global().async {
                continuation.resume(with: Result { try ListFixture.verify() })
            }
        }

        precondition(passed)
        try ServiceRegistry.clear(Store.self)
    }
}
