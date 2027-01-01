import Foundation

extension Bridge {
    package enum Timestamp: Codec {
        package static func read(_ native: Int64) -> Foundation.Date {
            Times.instant(native)
        }

        package static func write(_ value: Foundation.Date, _ memory: Memory) throws -> Int64 {
            try Times.microseconds(since1970: value)
        }
    }
}
