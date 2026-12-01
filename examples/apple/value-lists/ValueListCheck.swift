import Dispatch
import Foundation
import PolyGlueNativeABI
import ValueListBindings
import ValueListFixture

@main
enum ValueListCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift lists of text and bytes passed")
    }

    private static func verifyNativeProvider() async throws {
        try check(polyglue_fixture_set_value_list_store())
        let store = try ServiceRegistry.get(Store.self)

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
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }

        let text = String(repeating: "x", count: 32 * 1024 * 1024)
        do {
            _ = try await store.later(label: "x", values: [text, text])
            preconditionFailure("Expected the list payload limit to reject the call")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .resourceExhausted)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(Store.self, SwiftValueListStore())
        let passed = await withCheckedContinuation { continuation in
            DispatchQueue.global().async {
                continuation.resume(returning: polyglue_fixture_check_value_list_store() == 1)
            }
        }
        precondition(passed)
        try ServiceRegistry.clear(Store.self)
    }

    private static func check(_ status: polyglue_status) throws {
        guard status == POLYGLUE_OK else {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
