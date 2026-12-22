import Geo
import Maps

// Adds each distance to the meters walked before, so a negative start makes a result that fails to convert.
final class TripOdometer: Odometer, Swift.Sendable {
    private let start: Swift.Double

    init(start: Swift.Double) {
        self.start = start
    }

    func add(walked: Distance) throws -> Distance {
        Distance(meters: start + walked.meters)
    }
}
