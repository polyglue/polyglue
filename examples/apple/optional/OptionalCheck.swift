import Dispatch
import Foundation
import OptionalBindings
import OptionalFixture
import PolyGlueNativeABI

@main
enum OptionalCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift optional values passed")
    }

    private static func verifyNativeProvider() async throws {
        try check(polyglue_optional_fixture_set_service())
        let client = try ServiceRegistry.get(Preferences.self)
        let absent = try client.select(input: Search())
        let bytes = Data([0, 255])
        let present = try client.select(input: Search(filter: Selection(label: "", enabled: false, limit: 0, attachment: bytes)))
        let missing = try await client.lookup(query: nil)
        let empty = try await client.lookup(query: "")
        let unicode = "é\0💡"
        let copied = try await client.lookup(query: unicode)

        guard absent == nil, let present, present.label == "", present.enabled == false, present.limit == 0, present.attachment == bytes, missing == nil, empty == "", copied == unicode else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }

        let probe = try client.probe(limit: nil)
        let rejected = try client.probe(limit: -1)

        guard case .success(nil) = probe, case .failure(nil) = rejected else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(Preferences.self, SwiftPreferences())
        let status = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_optional_fixture_verify_service())
            }
        }

        try check(status)
        try ServiceRegistry.clear(Preferences.self)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
