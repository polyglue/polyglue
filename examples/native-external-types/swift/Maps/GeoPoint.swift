// The map point the app already uses, which PolyGlue never generates.
public struct GeoPoint: Swift.Sendable, Swift.Equatable {
    public let latitude: Swift.Double
    public let longitude: Swift.Double

    public init(latitude: Swift.Double, longitude: Swift.Double) {
        self.latitude = latitude
        self.longitude = longitude
    }
}
