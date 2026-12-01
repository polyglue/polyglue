import GreetingsBindings
import Synchronization

final class SwiftGreetingListener: GreetingListener, Sendable {
    let text = Mutex("")

    func onGreeting(greeting: Greeting) throws {
        text.withLock { $0 = greeting.text }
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
        print("Swift direct calls passed")
    }
}
