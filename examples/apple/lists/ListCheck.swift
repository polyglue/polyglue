import Dispatch
import ListBindings
import ListFixture
import PolyGlueNativeABI

@main
enum ListCheck {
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
        print("Swift scalar lists passed")
    }

    private static func verifyNativeProvider(_ context: pg_token) async throws {
        var token = pg_token()
        try check(pg_fixture_bind_list_store(context, &token))
        defer { precondition(pg_provider_release(token) == PG_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let store = try connect(Store.self, using: owner, in: context)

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
            throw PolyGlueRuntimeError(status: PG_INVALID_DESCRIPTOR)
        }
    }

    private static func verifySwiftProvider(_ context: pg_token) async throws {
        let owner = try bind(SwiftListStore(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(pg_provider_release(token) == PG_OK) }
        let passed = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: pg_fixture_check_list_store(context, token) == 1)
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
