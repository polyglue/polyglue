import ModeBindings

final class SwiftConfiguration: Configuration, Sendable {
    func configure(input: Envelope) -> Envelope { input }

    func invalidResult() -> Mode { .Current }

    func invalidFlags() -> Access { Access(rawValue: 2) }

    func select(mode: Mode, access: Access) -> Mode { access.isEmpty ? .Current : mode }
}
