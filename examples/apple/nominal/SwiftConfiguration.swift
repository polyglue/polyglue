import Household

final class SwiftConfiguration: Configuration, Sendable {
    func configure(input: Envelope) -> Envelope { input }

    func invalidResult() -> Availability { .current }

    func invalidFlags() -> Sharing { Sharing(rawValue: 2) }

    func select(availability: Availability, sharing: Sharing) -> Availability { sharing.isEmpty ? .current : availability }
}
