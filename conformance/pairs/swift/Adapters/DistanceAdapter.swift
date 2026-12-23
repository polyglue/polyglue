import Hosts

/// Converts between the distance of the app and its meters for Swift, and rejects a negative distance in both directions.
enum DistanceAdapter {
    static func toRepresentation(_ value: Distance) throws -> Double {
        try validated(value.meters)
    }

    static func fromRepresentation(_ value: Double) throws -> Distance {
        Distance(try validated(value))
    }

    private static func validated(_ meters: Double) throws -> Double {
        guard meters >= 0 else {
            throw NegativeValue()
        }

        return meters
    }
}
