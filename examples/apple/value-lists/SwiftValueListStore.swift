import Foundation
import ValueListBindings

final class SwiftValueListStore: Store {
    func echo(input: Envelope) throws -> Envelope {
        input
    }

    func names(input: [String]) throws -> [String] {
        input
    }

    func check(input: [Data]) throws -> PolyGlueResult<[String], [Data]> {
        input.isEmpty ? .success(["ok"]) : .failure(input)
    }

    func later(label: String, values: [String]) async throws -> [String] {
        await Task.yield()

        if label == "limit" {
            let text = String(repeating: "x", count: 32 * 1024 * 1024)
            return [text, text]
        }

        return values
    }

    func scalars(input: Scalars) throws -> Scalars {
        input
    }

    func bits(input: [Bool]) async throws -> [Bool] {
        input
    }
}
