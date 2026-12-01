import KeysBindings

final class SwiftEcho: Echo, Sendable {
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
        let keys = try Keys.create()
        try checkSets(keys)
        try checkMaps(keys)
        try checkNested(keys)
        try checkCanonicalKeys(keys)
        try checkOverloads(keys)
        print("Swift keys passed")
    }

    static func checkSets(_ keys: Keys) throws {
        let words = try keys.words(input: ["a", "", "ç"])
        let empty = try keys.words(input: [])
        let missing = try keys.switches(input: [true])
        let none = try keys.switches(input: [false, true])
        precondition(words == ["a", "", "ç", "cpp"] && empty == ["cpp"] && missing == [false] && none.isEmpty)

        let filled = try keys.maybe(input: nil)
        let cleared = try keys.maybe(input: [])
        let extended = try keys.maybe(input: [3])
        precondition(filled == [Int16.min] && cleared == nil && extended == [3, Int16.max])

        let rejects = try keys.rejectsDuplicates()
        precondition(rejects)
    }

    static func checkMaps(_ keys: Keys) throws {
        let totals = try keys.totals(input: ["one": 1, "min": Int64.min / 2])
        let numbers = try keys.numbers(input: [0: []])
        precondition(totals == ["one": 2, "min": Int64.min] && numbers == [0: [], UInt64.max: ["max", ""]])

        let tagged = try keys.tagged(input: [.light: nil, .dark: Tag(name: "x", level: 1)])
        precondition(tagged.count == 2 && tagged[.light]??.name == "filled" && tagged[.light]??.level == 1)
        precondition(tagged.keys.contains(.dark) && tagged[.dark]! == nil)
    }

    static func checkNested(_ keys: Keys) throws {
        let input = Shelf(labels: ["a"], counts: ["a": 5], shades: [.light], tags: [7: Tag(name: "seven", level: 7)], nested: ["primes": [2, 3]])
        let shelf = try keys.shelf(input: input)
        precondition(shelf.labels == ["a", "shelf"] && shelf.counts == ["a": 5, "shelf": 2] && shelf.shades == [.light, .dark])
        precondition(shelf.tags.count == 2 && shelf.tags[7]?.name == "seven" && shelf.tags[Int32.min]?.level == -1)
        precondition(shelf.nested == ["primes": [2, 3], "sizes": [1, Int32.max]])

        let shelves = try keys.shelves(input: [input, Shelf(labels: [], counts: [:], shades: [], tags: [:], nested: [:])])
        precondition(shelves.count == 2 && shelves[1].labels == ["shelf"] && shelves[1].nested == ["sizes": [0, Int32.max]])

        // C++ calls the Swift echo, which adds its own keys, and then asks it to describe two values through overloads.
        let relayed = try keys.relay(echo: SwiftEcho(), input: input)
        precondition(relayed.labels == ["a", "swift", "int7textx"] && relayed.counts == ["a": 5, "swift": 1])
    }

    // Swift String equality would merge U+00E9 and U+0065 U+0301, so text keys use their exact scalars.
    static func checkCanonicalKeys(_ keys: Keys) throws {
        let accents = try keys.accents()
        precondition(accents.count == 2 && accents[PolyGlueTextKey("\u{E9}")] == 1 && accents[PolyGlueTextKey("e\u{301}")] == 2)

        let words = try keys.words(input: [PolyGlueTextKey("\u{E9}"), PolyGlueTextKey("e\u{301}")])
        precondition(words.count == 3 && words.contains(PolyGlueTextKey("e\u{301}")))
        precondition(PolyGlueTextKey("\u{E9}") != PolyGlueTextKey("e\u{301}") && "\u{E9}" == "e\u{301}")
    }

    static func checkOverloads(_ keys: Keys) throws {
        let text = try keys.find(id: 42)
        let length = try keys.find(name: "four")
        precondition(text == "id42" && length == 4)
    }
}
