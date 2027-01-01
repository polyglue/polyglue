import Foundation
import PolyGlueObjC
import Tasks

// Swift imports the completion-handler methods and stream reads as async functions.
@main
struct ImportedTasksCheck {
    static func main() async throws {
        let bakery = try Bakery.shared()
        let count = try await bakery.count(Order(name: "a", size: 3))
        let repeated = try await bakery.repeat(Order(name: "b", size: 1))
        try await bakery.reset()
        let found = try await bakery.find("key")
        let missing = try await bakery.find("none")
        let receipt = try await bakery.open("h")
        let flagged = try await bakery.flag(false)
        precondition(count == 6 && repeated.name == "b!" && repeated.size == 2 && found == "found key" && missing == nil && flagged)
        let label = try receipt.label()
        precondition(label == "receipt h")

        do {
            _ = try await bakery.refuse()
            preconditionFailure("A failed operation returned a value")
        } catch ObjcStatus.invalidState {
        }

        // Swift imports the stream's completion method as an async next().
        let loaves = try bakery.loaves(2)
        var names: [String] = []

        while let loaf = try await loaves.next() {
            names.append(loaf.name)
        }

        let batch = try await bakery.batch(1)
        let first = try await batch.next()
        let last = try await batch.next()
        precondition(names == ["loaf 0", "loaf 1"] && first == "batch 0" && last == nil)

        try ObjcServiceRegistry.clear(Bakery.self)
        print("Imported Swift async passed")
    }
}
