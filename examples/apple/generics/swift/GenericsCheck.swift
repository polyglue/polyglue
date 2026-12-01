import CatalogBindings

// Reads a generic instance that C++ builds.
final class SwiftReader: Reader, Sendable {
    func read(page: PageTag) throws -> Int64 {
        Int64(page.items.count) * 100 + Int64(page.page) * 10 + page.total
    }
}

enum GenericsCheck {
    static func verify(_ condition: Bool, _ message: String) {
        guard condition else {
            fatalError(message)
        }
    }

    static func instances() throws {
        let catalog = try Catalog.create()
        let tags: TagPage = try catalog.tags(page: 4)
        verify(tags.items.map(\.label) == ["one", "two"] && tags.page == 4 && tags.total == 2, "A specialized instance keeps its alias and fields")

        let kinds = try catalog.kinds()
        verify(kinds.items == [.bold, .plain] && kinds.page == 1, "An enum instance keeps its default page")

        let words = try catalog.words()
        verify(words.items == ["alpha", "beta", "gamma"] && words.page == 7, "A string instance round-trips")

        let swapped = try catalog.swap(pair: PairTagKind(first: Tag(id: 9, label: "nine"), second: .bold))
        verify(swapped.first == .bold && swapped.second.label == "nine", "A two-argument instance swaps its arguments")

        let nested = try catalog.nested()
        verify(nested.items.map(\.items) == [[1, 2], []] && nested.items[1].page == 2, "A nested instance keeps every level")

        verify(try catalog.count(reader: SwiftReader()) == 232, "C++ hands a generic instance to a Swift reader")
    }
}

@main
struct Main {
    static func main() throws {
        try GenericsCheck.instances()
        print("Swift generics passed")
    }
}
