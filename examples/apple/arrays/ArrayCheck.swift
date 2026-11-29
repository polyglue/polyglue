import ArrayBindings
import ArrayFixture
import Dispatch
import PolyGlueNativeABI

@main
enum ArrayCheck {
    static func main() async throws {
        var context = pg_token()
        try check(pg_context_open(&context))
        let control = context
        defer { precondition(pg_context_release(control) == PG_OK) }

        try await verifyNativeProvider(control)
        try await verifySwiftProvider(control)

        let clock = ContinuousClock()
        let deadline = clock.now + .seconds(5)
        var status = pg_context_close(control)

        while status == PG_DRAIN_PENDING && clock.now < deadline {
            try await clock.sleep(for: .milliseconds(1))
            status = pg_context_close(control)
        }

        try check(status)
        print("Swift scalar arrays passed")
    }

    private static func verifyNativeProvider(_ context: pg_token) async throws {
        var token = pg_token()
        try check(pg_fixture_array_bind_cpp(context, &token))
        defer { precondition(pg_provider_release(token) == PG_OK) }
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
            throw PolyGlueRuntimeError(status: PG_INVALID_DESCRIPTOR)
        }
    }

    private static func verifySwiftProvider(_ context: pg_token) async throws {
        let owner = try bind(SwiftArrayStore(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(pg_provider_release(token) == PG_OK) }
        let passed = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: pg_fixture_array_check_cpp(context, token) == 1)
            }
        }

        precondition(passed)
    }

    private static func check(_ status: pg_status) throws {
        guard status == PG_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
