import Pairs

/// A counter with an owner that Swift implements.
final class SwiftNamedCounter: NamedCounter {
    private let counter: SwiftCounter
    private let person: String

    init(label: String, owner: String) {
        counter = SwiftCounter(label: label, start: 0)
        person = owner
    }

    func label() -> String {
        counter.label()
    }

    func owner() -> String {
        person
    }

    func add(amount: Int32) -> Int32 {
        counter.add(amount: amount)
    }
}
