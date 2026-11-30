import Dispatch
import Foundation
import PolyGlueNativeABI
import ValueListBindings
import ValueListFixture

@main
enum ValueListCheck {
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
        print("Swift lists of text and bytes passed")
    }

    private static func verifyNativeProvider(_ context: polyglue_token) async throws {
        var token = polyglue_token()
        try check(polyglue_fixture_bind_value_list_store(context, &token))
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let store = try connect(Store.self, using: owner, in: context)

        let names = ["é", "a\0b", "", "é"]
        var source = Data([0xff, 0])
        let blobs = [source, Data(), source]
        let echoed = try store.echo(input: Envelope(payload: Batch(label: "x", names: names, blobs: blobs)))
        source[0] = 3
        precondition(echoed.payload?.names == names && echoed.payload?.blobs == blobs)
        let omitted = try store.echo(input: Envelope(payload: Batch(label: "x")))
        let empty = try store.echo(input: Envelope(payload: Batch(label: "x", names: [], blobs: [])))
        precondition(omitted.payload?.names == ["first", "", "first"] && omitted.payload?.blobs == nil)
        precondition(empty.payload?.names.isEmpty == true && empty.payload?.blobs?.isEmpty == true)

        let synchronous = try store.names(input: names)
        let asynchronous = try await store.later(label: "x", values: names)
        precondition(synchronous == names && asynchronous == names)
        let success = try store.check(input: [])
        let failure = try store.check(input: blobs)
        guard case .success(["ok"]) = success, case .failure(let rejected) = failure, rejected == blobs else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_DESCRIPTOR)
        }

        let text = String(repeating: "x", count: 32 * 1024 * 1024)
        do {
            _ = try await store.later(label: "x", values: [text, text])
            preconditionFailure("Expected the list payload limit to reject the call")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == POLYGLUE_RESOURCE_EXHAUSTED)
        }
    }

    private static func verifySwiftProvider(_ context: polyglue_token) async throws {
        let owner = try bind(SwiftValueListStore(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let passed = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_fixture_check_value_list_store(context, token) == 1)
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
