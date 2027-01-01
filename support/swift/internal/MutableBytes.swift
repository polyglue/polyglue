import Foundation
import polyglue

extension Bridge {
    /// Bytes that one call changes in place.
    package enum MutableBytes {
        /// Lends the data of the caller.
        package static func lend<Output>(_ value: inout Data, _ body: (polyglue_mutable_bytes_view) throws -> Output) rethrows -> Output {
            try value.withUnsafeMutableBytes { bytes in
                try body(polyglue_mutable_bytes_view(data: bytes.bindMemory(to: UInt8.self).baseAddress, size: UInt64(bytes.count)))
            }
        }

        /// Gives an implementation a copy, whose bytes go back when it returns. The number of bytes stays.
        package static func edit<Output>(_ view: polyglue_mutable_bytes_view, _ body: (inout Data) throws -> Output) throws -> Output {
            var value = Data(UnsafeBufferPointer(start: view.data, count: Int(view.size)))
            let output = try body(&value)

            guard value.count == Int(view.size) else {
                throw PolyGlueRuntimeError(.invalidArgument)
            }

            if let data = view.data {
                value.copyBytes(to: data, count: value.count)
            }

            return output
        }
    }
}
