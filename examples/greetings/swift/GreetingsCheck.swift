import GreetingsBindings
import Synchronization

final class SwiftGreetingListener: GreetingListener, Sendable {
    let text = Mutex("")

    func onGreeting(greeting: Greeting) throws {
        text.withLock { $0 = greeting.text }
    }
}

// The relay greets with the C++ greeter it receives and hands the same greeter back.
final class SwiftGreeterRelay: GreeterRelay, Sendable {
    func forward(greeter: Greeter, name: String) throws -> Greeter {
        _ = try greeter.greet(name: name)
        return greeter
    }
}

@main
struct GreetingsCheck {
    // Swift calls the C++ factory on the type itself and passes its own listener as an ordinary argument.
    static func main() throws {
        let greeter = try Greeter.create(prefix: "Hello")
        let greeting = try greeter.greet(name: "Ana")
        precondition(greeting.text == "Hello, Ana")

        let listener = SwiftGreetingListener()
        let count = try greeter.announce(listener: listener, name: "Bia")
        precondition(count == 2)
        precondition(listener.text.withLock { $0 } == "Hello, Bia")

        let relayed = try greeter.relay(relay: SwiftGreeterRelay(), name: "Caio")
        precondition(relayed.text == "Relayed, Caio" && relayed.count == 2)

        // A record carries a C++ greeter to Swift, and another carries a Swift listener to C++.
        let badge = try greeter.badge(title: "Hey")
        let badgeGreeting = try badge.greeter.greet(name: "Eva")
        precondition(badge.title == "Hey" && badgeGreeting.text == "Hey, Eva")

        let noted = SwiftGreetingListener()
        let copy = SwiftGreetingListener()
        let posted = try greeter.post(note: Note(name: "Fia", listener: noted), copy: copy)
        precondition(posted == 3)
        precondition(noted.text.withLock { $0 } == "Hello, Fia" && copy.text.withLock { $0 } == "Hello, Fia")
        print("Swift direct calls passed")
    }
}
