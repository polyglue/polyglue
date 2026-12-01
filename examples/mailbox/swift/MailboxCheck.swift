import MailboxBindings
import Synchronization

final class SwiftListener: Listener, Sendable {
    let texts = Mutex<[String]>([])

    func heard(text: String) throws {
        texts.withLock { $0.append(text) }
    }
}

@main
struct MailboxCheck {
    // The static setup sets the C++ post office, Swift calls it asynchronously with its own listener, and Swift reaches the static clock of an interface it can implement through ClockStatics.
    static func main() async throws {
        try Setup.install()

        let office = try ServiceRegistry.get(PostOffice.self)
        let listener = SwiftListener()
        let first = try await office.send(listener: listener, text: "Ana")
        let second = try await office.send(listener: listener, text: "Bia")
        let numbers = (try first.number(), try second.number())
        precondition(numbers == (1, 2))
        precondition(listener.texts.withLock { $0 } == ["Ana", "Bia"])

        let clock = try ClockStatics.system()
        let ticks = (try clock.ticks(), try clock.ticks())
        precondition(ticks == (1, 2))
        print("Swift mailbox passed")
    }
}
