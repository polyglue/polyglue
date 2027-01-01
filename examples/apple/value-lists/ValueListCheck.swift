import Dispatch
import Foundation
import Lists
import PolyGlue

@main
enum ValueListCheck {
    static func main() async throws {
        try await verifyNativeProvider()
        try await verifySwiftProvider()
        print("Swift lists of text and bytes passed")
    }

    private static func verifyNativeProvider() async throws {
        try ValueListFixture.setService()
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

        let text = String(repeating: "x", count: 64 * 1024 * 1024 + 1)
        do {
            _ = try await store.later(label: "x", values: [text])
            preconditionFailure("Expected the limit of a text to reject the call")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .resourceExhausted)
        }
    }

    private static func verifySwiftProvider() async throws {
        try ServiceRegistry.set(Store.self, SwiftValueListStore())
        let passed = try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Bool, any Error>) in
            DispatchQueue.global().async {
                continuation.resume(with: Result { try ValueListFixture.verify() })
            }
        }
        precondition(passed)
        try ServiceRegistry.clear(Store.self)
    }
}
