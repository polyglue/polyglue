import Pairs

/// The clerk that Swift implements.
final class SwiftClerk: Clerk, Sendable {
    private let number: Int32

    init(number: Int32) {
        self.number = number
    }

    func name() -> String {
        "swift:\(number)"
    }
}
