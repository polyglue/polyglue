import Foundation
import polyglue

extension Bridge {
    package enum Bytes: Codec {
        package static func read(_ native: polyglue_bytes_view) -> Data {
            Data(UnsafeBufferPointer(start: native.data, count: Int(native.size)))
        }

        /// The C value borrows the bytes of the data, which the call keeps.
        package static func write(_ value: Data, _ memory: Memory) -> polyglue_bytes_view {
            let data = value as NSData
            memory.keep(data)
            return polyglue_bytes_view(data: data.length == 0 ? nil : data.bytes.assumingMemoryBound(to: UInt8.self), size: UInt64(data.length))
        }
    }
}
