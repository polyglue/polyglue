import Keys
import PolyGlue

final class SwiftStocker: Stocker, Sendable {
    func shelf(input: Shelf) throws -> Shelf {
        Shelf(labels: input.labels.union(["swift"]), counts: input.counts.merging(["swift": 1]) { first, _ in first }, shades: input.shades, tags: input.tags, nested: input.nested)
    }

    func describe(value: Int32) throws -> String {
        "int\(value)"
    }

    func describe(value: String) throws -> String {
        "text\(value)"
    }
}

@main
struct KeysCheck {
    // Sets and maps cross between Swift and C++ in both directions, inside records, lists, optionals and other maps, and text keys keep their exact scalars.
    static func main() throws {
        let pantry = try Pantry.create()
        try checkSets(pantry)
        try checkMaps(pantry)
        try checkNested(pantry)
        try checkCanonicalKeys(pantry)
        try checkOverloads(pantry)
        print("Swift keys passed")
    }

    static func checkSets(_ pantry: Pantry) throws {
        let words = try pantry.words(input: ["a", "", "ç"])
        let empty = try pantry.words(input: [])
        let missing = try pantry.switches(input: [true])
        let none = try pantry.switches(input: [false, true])
        precondition(words == ["a", "", "ç", "cpp"] && empty == ["cpp"] && missing == [false] && none.isEmpty)

        let filled = try pantry.maybe(input: nil)
        let cleared = try pantry.maybe(input: [])
        let extended = try pantry.maybe(input: [3])
        precondition(filled == [Int16.min] && cleared == nil && extended == [3, Int16.max])
    }

    static func checkMaps(_ pantry: Pantry) throws {
        let totals = try pantry.totals(input: ["one": 1, "min": Int64.min / 2])
        let numbers = try pantry.numbers(input: [0: []])
        precondition(totals == ["one": 2, "min": Int64.min] && numbers == [0: [], UInt64.max: ["max", ""]])

        let tagged = try pantry.tagged(input: [.light: nil, .dark: Tag(name: "x", level: 1)])
        precondition(tagged.count == 2 && tagged[.light]??.name == "filled" && tagged[.light]??.level == 1)
        precondition(tagged.keys.contains(.dark) && tagged[.dark]! == nil)
    }

    static func checkNested(_ pantry: Pantry) throws {
        let input = Shelf(labels: ["a"], counts: ["a": 5], shades: [.light], tags: [7: Tag(name: "seven", level: 7)], nested: ["primes": [2, 3]])
        let shelf = try pantry.shelf(input: input)
        precondition(shelf.labels == ["a", "shelf"] && shelf.counts == ["a": 5, "shelf": 2] && shelf.shades == [.light, .dark])
        precondition(shelf.tags.count == 2 && shelf.tags[7]?.name == "seven" && shelf.tags[Int32.min]?.level == -1)
        precondition(shelf.nested == ["primes": [2, 3], "sizes": [1, Int32.max]])

        let shelves = try pantry.shelves(input: [input, Shelf(labels: [], counts: [:], shades: [], tags: [:], nested: [:])])
        precondition(shelves.count == 2 && shelves[1].labels == ["shelf"] && shelves[1].nested == ["sizes": [0, Int32.max]])

        // C++ calls the Swift stocker, which adds its own keys, and then asks it to describe two values through overloads.
        let relayed = try pantry.relay(stocker: SwiftStocker(), input: input)
        precondition(relayed.labels == ["a", "swift", "int7textx"] && relayed.counts == ["a": 5, "swift": 1])
    }

    // Swift String equality would merge U+00E9 and U+0065 U+0301, so text keys use their exact scalars.
    static func checkCanonicalKeys(_ pantry: Pantry) throws {
        // C++ holds both spellings of an accented letter, which Swift finds equal, so the call fails instead of losing one of the two keys.
        precondition("\u{E9}" == "e\u{301}")

        do {
            _ = try pantry.accents()
            preconditionFailure("Two keys that Swift finds equal cannot share a dictionary")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .conversionFailed)
        }

        let words = try pantry.words(input: ["\u{E9}", "oak"])
        precondition(words.count == 3 && words.contains("\u{E9}"))
    }

    static func checkOverloads(_ pantry: Pantry) throws {
        let text = try pantry.find(id: 42)
        let length = try pantry.find(name: "four")
        precondition(text == "id42" && length == 4)
    }
}
