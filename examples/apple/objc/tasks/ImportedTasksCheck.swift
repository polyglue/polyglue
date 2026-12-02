import Foundation
import Tasks

// Swift imports the completion-handler methods as async functions.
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

        try BakeryService.clear()
        print("Imported Swift async passed")
    }
}
