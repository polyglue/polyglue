import Pairs
import Synchronization

/// A counter that Swift implements.
final class SwiftCounter: Counter, Sendable {
    private let name: String
    private let sum: Atomic<Int32>

    init(label: String, start: Int32) {
        name = label
        sum = Atomic(start)
    }

    var total: Int32 {
        sum.load(ordering: .sequentiallyConsistent)
    }

    func label() -> String {
        name
    }

    func add(amount: Int32) -> Int32 {
        sum.add(amount, ordering: .sequentiallyConsistent).newValue
    }
}
