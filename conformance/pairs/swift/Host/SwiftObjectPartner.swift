import Pairs
import Synchronization

/// The partner that Swift implements for interface references and callbacks.
final class SwiftObjectPartner: ObjectPartner, Sendable {
    private let kept = Mutex<(@Sendable (Int32) throws -> Int32)?>(nil)

    func createCounter(label: String, start: Int32) -> any Counter & Sendable {
        SwiftCounter(label: label, start: start)
    }

    func createNamed(label: String, owner: String) -> any NamedCounter & Sendable {
        SwiftNamedCounter(label: label, owner: owner)
    }

    func echoCounter(counter: any Counter & Sendable) -> any Counter & Sendable {
        counter
    }

    func echoNamed(counter: any NamedCounter & Sendable) -> any Counter & Sendable {
        counter
    }

    func useCounter(counter: any Counter & Sendable, amount: Int32) throws -> String {
        "\(try counter.label()):\(try counter.add(amount: amount))"
    }

    func useNamed(counter: any NamedCounter & Sendable, amount: Int32) throws -> String {
        "\(try counter.label()):\(try counter.owner()):\(try counter.add(amount: amount))"
    }

    func callScoped(step: (Int32) throws -> Int32) throws -> Int32 {
        try step(1) + step(2) + step(3)
    }

    // The compiler keeps a scoped closure inside its call, so a late call cannot exist in Swift.
    func refusesLateStep() -> Bool {
        true
    }

    func keep(step: @escaping @Sendable (Int32) throws -> Int32) {
        kept.withLock { $0 = step }
    }

    func callKept(value: Int32) throws -> Int32 {
        guard let step = kept.withLock({ $0 }) else {
            throw SwiftPairError("The Swift partner holds no step")
        }

        return try step(value)
    }

    func forget() {
        kept.withLock { $0 = nil }
    }

    func callOnce(step: (Int32) throws -> Int32, value: Int32) throws -> Bool {
        _ = try step(value)
        return try SwiftRecorder.failure { _ = try step(value) } != .ok
    }

    func createStep(amount: Int32) -> (Int32) throws -> Int32 {
        { $0 + amount }
    }
}
