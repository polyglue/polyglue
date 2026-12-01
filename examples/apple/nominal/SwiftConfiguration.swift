import ModeBindings

final class SwiftConfiguration: Configuration, Sendable {
    func configure(input: Envelope) -> Envelope { input }

    func invalidResult() -> Mode { .current }

    func invalidFlags() -> Access { Access(rawValue: 2) }

    func select(mode: Mode, access: Access) -> Mode { access.isEmpty ? .current : mode }
}
