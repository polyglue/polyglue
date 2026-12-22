import Geo
import Maps

// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
final class EastTracker: Tracker, Swift.Sendable {
    private let degrees: Swift.Double

    init(degrees: Swift.Double) {
        self.degrees = degrees
    }

    func report(point: GeoPoint) throws -> GeoPoint {
        GeoPoint(latitude: point.latitude, longitude: point.longitude + degrees)
    }
}
