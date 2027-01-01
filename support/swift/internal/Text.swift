import polyglue

extension Bridge {
    package enum Text: Codec {
        package static func read(_ native: polyglue_bytes_view) throws -> String {
            let bytes = UnsafeBufferPointer(start: native.data, count: Int(native.size))
            let text = String(decoding: bytes, as: UTF8.self)

            // Decoding replaces what is not UTF-8, so such a text reads back as other bytes. The initializer that validates needs macOS 15 and iOS 18.
            guard text.utf8.elementsEqual(bytes) else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return text
        }

        package static func write(_ value: String, _ memory: Memory) -> polyglue_bytes_view {
            polyglue_bytes_view(data: memory.copy(value.utf8), size: UInt64(value.utf8.count))
        }
    }
}
