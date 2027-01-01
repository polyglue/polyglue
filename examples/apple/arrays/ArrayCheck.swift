import Arrays
import Dispatch
import PolyGlue

@main
enum ArrayCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift scalar arrays passed")
    }

    private static func verifyNativeProvider() async throws {
        try ArraysFixture.setService()
        let store = try ServiceRegistry.get(Store.self)

        let received = try store.echo(input: Recording(label: "x"))
        let empty = try store.echo(input: Recording(label: "x", enabled: [], samples: []))
        var input: [UInt64] = [UInt64.max, 9_007_199_254_740_993]
        let wide = try store.wide(input: input)
        input[0] = 0
        let negativeZero = Float(bitPattern: 0x80000000)
        let inspected = try store.inspect(input: [negativeZero])
        let rejected = try store.inspect(input: nil)
        let readings = try await store.measure(label: "x", readings: [0.5, -8])

        precondition(received.enabled == [true, false] && received.samples == nil)
        precondition(empty.enabled.isEmpty && empty.samples?.isEmpty == true)
        precondition(wide == [UInt64.max, 9_007_199_254_740_993] && readings == [0.5, -8])

        guard case .success(let samples) = inspected, samples.first?.bitPattern == 0x80000000, case .failure([true, false]) = rejected else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(Store.self, SwiftArrayStore())
        let passed = try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Bool, any Error>) in
            DispatchQueue.global().async {
                continuation.resume(with: Result { try ArraysFixture.verify() })
            }
        }

        precondition(passed)
        try ServiceRegistry.clear(Store.self)
    }
}
