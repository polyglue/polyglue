// The distance in meters the app already uses, which PolyGlue never generates.
public struct Distance: Swift.Sendable, Swift.Equatable {
    public let meters: Swift.Double

    public init(meters: Swift.Double) {
        self.meters = meters
    }
}
