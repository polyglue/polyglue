// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public final class Marker: Swift.Sendable {
    public let title: Swift.String
    private let onTap: @Sendable () throws -> Swift.Int32

    public init(title: Swift.String, onTap: @escaping @Sendable () throws -> Swift.Int32) {
        self.title = title
        self.onTap = onTap
    }

    public func tap() throws -> Swift.Int32 {
        try onTap()
    }
}
