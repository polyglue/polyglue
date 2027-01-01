import polyglue

extension Bridge {
    /// A list of bytes, which crosses as one block.
    package enum ByteList: Codec {
        package static func read(_ native: polyglue_bytes_view) -> [UInt8] {
            Array(UnsafeBufferPointer(start: native.data, count: Int(native.size)))
        }

        package static func write(_ value: [UInt8], _ memory: Memory) -> polyglue_bytes_view {
            polyglue_bytes_view(data: memory.copy(value), size: UInt64(value.count))
        }
    }
}
