// Signed elapsed time in whole nanoseconds. Swift.Duration reaches attoseconds and beyond the int64 nanosecond range, so converting one fails instead of rounding or wrapping.
public struct PolyGlueDuration: Swift.Sendable, Swift.Hashable, Swift.Comparable {
    public let nanoseconds: Swift.Int64

    public init(nanoseconds: Swift.Int64) {
        self.nanoseconds = nanoseconds
    }

    @available(macOS 13, iOS 16, tvOS 16, watchOS 9, macCatalyst 16, *)
    public init(_ duration: Swift.Duration) throws {
        let (seconds, attoseconds) = duration.components

        guard attoseconds % 1_000_000_000 == 0 else {
            throw PolyGlueRuntimeError(.precisionLoss)
        }

        let (scaled, multiplied) = seconds.multipliedReportingOverflow(by: 1_000_000_000)
        let (nanoseconds, added) = scaled.addingReportingOverflow(attoseconds / 1_000_000_000)

        guard !multiplied, !added else {
            throw PolyGlueRuntimeError(.conversionFailed)
        }

        self.nanoseconds = nanoseconds
    }

    @available(macOS 13, iOS 16, tvOS 16, watchOS 9, macCatalyst 16, *)
    public var duration: Swift.Duration {
        .nanoseconds(nanoseconds)
    }

    public static func < (left: Self, right: Self) -> Swift.Bool {
        left.nanoseconds < right.nanoseconds
    }
}
