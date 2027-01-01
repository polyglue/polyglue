import Greetings
import PolyGlue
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

// A failure whose description is the safe message the C++ caller receives.
struct SwiftRefusal: Error, CustomStringConvertible {
    var description: String { "The listener refused" }
}

// The listener refuses every greeting, so its failure crosses into C++ and back to the Swift caller.
final class SwiftRefusingListener: GreetingListener, Sendable {
    func onGreeting(greeting: Greeting) throws {
        throw SwiftRefusal()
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

        // A C++ failure reaches Swift with the operation and safe message it published.
        do {
            _ = try greeter.greet(name: "")
            preconditionFailure("An empty name must fail")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed && error.details?.operation == "greetings.Greeter.greet" && error.details?.message == "A greeting needs a name")
        }

        // A Swift listener's failure crosses into C++ and comes back with the listener's operation and message.
        do {
            _ = try greeter.announce(listener: SwiftRefusingListener(), name: "Gil")
            preconditionFailure("A refusing listener must fail the call")
        } catch let error as PolyGlueRuntimeError {
            precondition(error.status == .providerFailed && error.details?.operation == "greetings.GreetingListener.onGreeting" && error.details?.message == "The listener refused")
        }

        print("Swift direct calls passed")
    }
}
