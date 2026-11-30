import Dispatch
import Foundation
import OptionalBindings
import OptionalFixture
import PolyGlueNativeABI

@main
enum OptionalCheck {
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
        print("Swift optional values passed")
    }

    private static func verifyNativeProvider(_ context: polyglue_token) async throws {
        var token = polyglue_token()
        try check(polyglue_optional_fixture_bind(context, &token))
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let owner = try PolyGlueProvider(retaining: token)
        let client = try connect(Preferences.self, using: owner, in: context)
        let absent = try client.select(input: Search())
        let bytes = Data([0, 255])
        let present = try client.select(input: Search(filter: Selection(label: "", enabled: false, limit: 0, attachment: bytes)))
        let missing = try await client.lookup(query: nil)
        let empty = try await client.lookup(query: "")
        let unicode = "é\0💡"
        let copied = try await client.lookup(query: unicode)

        guard absent == nil, let present, present.label == "", present.enabled == false, present.limit == 0, present.attachment == bytes, missing == nil, empty == "", copied == unicode else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_DESCRIPTOR)
        }

        let probe = try client.probe(limit: nil)
        let rejected = try client.probe(limit: -1)

        guard case .success(nil) = probe, case .failure(nil) = rejected else {
            throw PolyGlueRuntimeError(status: POLYGLUE_INVALID_DESCRIPTOR)
        }
    }

    private static func verifySwiftProvider(_ context: polyglue_token) async throws {
        let owner = try bind(SwiftPreferences(), in: context)
        let token = try owner.retainNativeOwner()
        defer { precondition(polyglue_provider_release(token) == POLYGLUE_OK) }
        let status = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_optional_fixture_verify(context, token))
            }
        }

        try check(status)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
