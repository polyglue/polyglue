import Foundation
import Labels
import PolyGlue

struct Refusal: Error, CustomStringConvertible {
    var description: String { "The closure refused" }
}

// Properties, closures and string interpolation cannot throw, so they call the annotated operations as plain functions.
struct Tag {
    let name: String
    let price: Price

    var title: String { TextFormat.upper(text: name) }
    var line: String { "\(title): \(price.label())" }
}

@main
struct NothrowCheck {
    // Without an argument every call succeeds. With one, an annotated operation fails and must stop the process.
    static func main() async throws {
        switch CommandLine.arguments.dropFirst().first {
        case "native":
            _ = TextFormat.upper(text: "")
        case "closure":
            _ = TextFormat.convert(words: ["a"]) { _ in throw Refusal() }
        default:
            try await run()
        }
    }

    static func run() async throws {
        let price = Price.create(cents: 1250)
        precondition(Tag(name: "tea", price: price).line == "TEA: 12 EUR")
        precondition(["a", "b"].map { TextFormat.upper(text: $0) } == ["A", "B"])
        precondition(TextFormat.join(words: ["a", "b"], separator: "-") == "a-b")
        precondition(TextFormat.convert(words: ["a", "b"]) { $0 + "!" } == ["a!", "b!"])

        var bytes = Data([1, 2, 3])
        TextFormat.clear(target: &bytes)
        TextFormat.reset()
        precondition(bytes == Data([0, 0, 0]))

        // An operation without the annotation still throws, and so does an async one.
        let share = try price.split(parts: 2)
        let loaded = try await TextFormat.load(name: "menu")
        precondition(share == 625 && loaded == "menu")

        do {
            _ = try price.split(parts: 0)
            preconditionFailure("A price without parts must fail")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed && error.details?.message == "A price needs at least one part")
        }

        print("Swift nothrow passed")
    }
}
