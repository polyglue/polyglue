/// The distance in meters that the Swift app already has.
public struct Distance: Equatable, Sendable {
    public let meters: Double

    public init(_ meters: Double) {
        self.meters = meters
    }
}
