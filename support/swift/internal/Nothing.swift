extension Bridge {
    /// A method without a result, or a success without a value.
    package enum Nothing: Codec {
        package static var size: UInt64 {
            0
        }

        package static func read(_ native: UInt8) {}

        package static func write(_ value: Void, _ memory: Memory) -> UInt8 {
            0
        }

        package static func payload(_ item: UnsafeRawPointer?) {}

        package static func place(_ value: Void, _ memory: Memory) -> UnsafeRawPointer? {
            nil
        }
    }
}
