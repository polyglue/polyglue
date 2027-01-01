import Foundation

extension Bridge {
    package enum Duration: Codec {
        package static func read(_ native: Int64) -> TimeInterval {
            Times.interval(native)
        }

        package static func write(_ value: TimeInterval, _ memory: Memory) throws -> Int64 {
            try Times.nanoseconds(value)
        }
    }
}
