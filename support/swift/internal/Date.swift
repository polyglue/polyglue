import Foundation

extension Bridge {
    package enum Date: Codec {
        package static func read(_ native: Int64) throws -> DateComponents {
            try Times.date(native)
        }

        package static func write(_ value: DateComponents, _ memory: Memory) throws -> Int64 {
            try Times.days(value)
        }
    }
}
