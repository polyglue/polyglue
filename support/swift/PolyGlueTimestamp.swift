import Foundation

// An exact UTC instant in microseconds since 1970-01-01T00:00:00Z. Foundation.Date keeps seconds in a double, so a conversion from a Date accepts it only when it is the closest double to a whole microsecond.
public struct PolyGlueTimestamp: Swift.Sendable, Swift.Hashable, Swift.Comparable {
    public let microseconds: Swift.Int64

    public init(microseconds: Swift.Int64) {
        self.microseconds = microseconds
    }

    public init(_ date: Foundation.Date) throws {
        let scaled = (date.timeIntervalSince1970 * 1_000_000).rounded()

        guard scaled.isFinite, scaled >= -9_223_372_036_854_775_808, scaled < 9_223_372_036_854_775_808 else {
            throw PolyGlueRuntimeError(.conversionFailed)
        }

        let microseconds = Swift.Int64(scaled)

        guard Foundation.Date(timeIntervalSince1970: Swift.Double(microseconds) / 1_000_000) == date else {
            throw PolyGlueRuntimeError(.precisionLoss)
        }

        self.microseconds = microseconds
    }

    public var date: Foundation.Date {
        Foundation.Date(timeIntervalSince1970: Swift.Double(microseconds) / 1_000_000)
    }

    public static func < (left: Self, right: Self) -> Swift.Bool {
        left.microseconds < right.microseconds
    }
}
