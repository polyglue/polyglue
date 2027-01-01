import Foundation

extension Bridge {
    package enum Time: Codec {
        package static func read(_ native: Int64) throws -> DateComponents {
            try Times.time(native)
        }

        package static func write(_ value: DateComponents, _ memory: Memory) throws -> Int64 {
            try Times.microseconds(value)
        }
    }
}
