import Hosts

/// Converts between the mark of the app and its representation for Swift, and rejects a negative weight in both directions.
enum MarkAdapter {
    static func toRepresentation(_ value: Mark) throws -> MarkValue {
        MarkValue(label: value.label, weight: try validated(value.weight))
    }

    static func fromRepresentation(_ value: MarkValue) throws -> Mark {
        Mark(label: value.label, weight: try validated(value.weight))
    }

    private static func validated(_ weight: Double) throws -> Double {
        guard weight >= 0 else {
            throw NegativeValue()
        }

        return weight
    }
}
