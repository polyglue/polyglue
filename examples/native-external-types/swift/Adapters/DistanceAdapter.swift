import Maps

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
enum DistanceAdapter {
    static func toRepresentation(_ value: Distance) throws -> Swift.Double {
        try validated(value.meters)
    }

    static func fromRepresentation(_ value: Swift.Double) throws -> Distance {
        Distance(meters: try validated(value))
    }

    private static func validated(_ meters: Swift.Double) throws -> Swift.Double {
        guard meters.isFinite, meters >= 0.0 else {
            throw MapError.negativeDistance
        }

        return meters
    }
}
