import CatalogBindings
import Foundation

@main
struct ImportedCatalogCheck {
    static func main() throws {
        try autoreleasepool {
            precondition(lowest == Int64.min && highest == UInt64.max && negativeZero.sign == .minus)
            precondition(greeting == "Café" && favorite == .Back && shelves == [NSNumber(value: Shelf.Back.rawValue), NSNumber(value: Shelf.Front.rawValue)])

            let catalog = try Catalog.create()
            let found = try catalog.find("Dune")
            precondition(found.isSuccess && found.value?.title == "Dune" && found.value?.shelf == .Back)
            let locked = try catalog.find("Locked")
            precondition(!locked.isSuccess && locked.error == .Locked)
            let removed = try catalog.remove("Dune")
            precondition(removed == VoidFaultResult.success())

            let books = try catalog.books()
            precondition(books.map(\.title) == ["Dune", "Emma"])
            let ordered = try catalog.order(SwiftSorter(), books: books.reversed())
            precondition(ordered.map(\.title) == ["Dune", "Emma"])
            print("Imported Swift catalog passed")
        }
    }
}

final class SwiftSorter: NSObject, Sorter {
    func sort(_ books: [Book], shelves: [NSNumber]) throws -> [Book] {
        shelves.flatMap { shelf in books.filter { $0.shelf.rawValue == shelf.int32Value } }
    }
}
