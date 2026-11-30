import ArrayBindings
import ArrayFixture
import Dispatch
import PolyGlueNativeABI

@main
enum ArrayCheck {
    static func main() async throws {
        var context = polyglue_token()
        try check(polyglue_context_open(&context))
        let control = context
        defer { precondition(polyglue_context_release(control) == POLYGLUE_OK) }

        try await verifyNativeProvider(control)
        try await verifySwiftProvider(control)

        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)
        var status = polyglue_context_close(control)

        while status == POLYGLUE_DRAIN_PENDING && clock.now < deadline {
            try await clock.sleep(for: .milliseconds(1))
            status = polyglue_context_close(control)
        }

        try check(status)
        print("Swift scalar arrays passed")
    }

    private static func verifyNativeProvider(_ context: polyglue_token) async throws {
        var token = polyglue_token()
        try check(polyglue_fixture_array_bind_cpp(context, &token))
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let store = try connect(Store.self, using: owner, in: context)

        let received = try store.echo(input: Packet(label: "x"))
        let empty = try store.echo(input: Packet(label: "x", enabled: [], samples: []))
        var input: ContiguousArray<UInt64> = [UInt64.max, 9_007_199_254_740_993]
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
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_DESCRIPTOR)
        }
    }

    private static func verifySwiftProvider(_ context: polyglue_token) async throws {
        let owner = try bind(SwiftArrayStore(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let passed = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_fixture_array_check_cpp(context, token) == 1)
            }
        }

        precondition(passed)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
