import Mailbox
import Synchronization

final class SwiftRecipient: Recipient, Sendable {
    let texts = Mutex<[String]>([])

    func heard(text: String) throws {
        texts.withLock { $0.append(text) }
    }
}

@main
struct MailboxCheck {
    // Swift reaches the one shared C++ post office, calls it asynchronously with its own recipient, and reaches the static clock of an interface it can implement through ClockStatics.
    static func main() async throws {
        let office = try PostOffice.shared()
        let recipient = SwiftRecipient()
        let first = try await office.send(recipient: recipient, text: "Ana")
        let second = try await office.send(recipient: recipient, text: "Bia")
        let numbers = (try first.number(), try second.number())
        precondition(numbers == (1, 2))
        precondition(recipient.texts.withLock { $0 } == ["Ana", "Bia"])

        let clock = try ClockStatics.system()
        let ticks = (try clock.ticks(), try clock.ticks())
        precondition(ticks == (1, 2))
        print("Swift mailbox passed")
    }
}
