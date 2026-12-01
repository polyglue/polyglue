import Foundation
import TasksBindings

// Swift imports the completion-handler methods as async functions.
@main
struct ImportedTasksCheck {
    static func main() async throws {
        try Setup.install()
        let tasks = try TasksService.get()
        let count = try await tasks.count(Job(name: "a", size: 3))
        let echoed = try await tasks.echo(Job(name: "b", size: 1))
        try await tasks.reset()
        let found = try await tasks.find("key")
        let missing = try await tasks.find("none")
        let handle = try await tasks.open("h")
        let flagged = try await tasks.flag(false)
        precondition(count == 6 && echoed.name == "b!" && echoed.size == 2 && found == "found key" && missing == nil && flagged)
        let label = try handle.label()
        precondition(label == "handle h")

        do {
            _ = try await tasks.refuse()
            preconditionFailure("A failed operation returned a value")
        } catch ObjcStatus.invalidState {
        }

        try TasksService.clear()
        print("Imported Swift async passed")
    }
}
