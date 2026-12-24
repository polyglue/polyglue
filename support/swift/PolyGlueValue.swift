import Foundation
import polyglue

extension PolyGlueSupport {
    package enum Values {
        package static func withView<Result>(_ value: Swift.String, _ body: (polyglue_bytes_view) throws -> Result) rethrows -> Result {
            var text = value

            return try text.withUTF8 { bytes in
                try body(polyglue_bytes_view(data: bytes.baseAddress, size: Swift.UInt64(bytes.count)))
            }
        }

        package static func withView<Result>(_ value: Foundation.Data, _ body: (polyglue_bytes_view) throws -> Result) rethrows -> Result {
            try value.withUnsafeBytes { (bytes: Swift.UnsafeRawBufferPointer) in
                let data = bytes.bindMemory(to: Swift.UInt8.self)
                return try body(polyglue_bytes_view(data: data.baseAddress, size: Swift.UInt64(data.count)))
            }
        }

        // A MutableDataView writes into the caller's Data in place for the call, so nothing is copied back afterwards.
        package static func withMutableView<Result>(_ value: inout Foundation.Data, _ body: (polyglue_mutable_bytes_view) throws -> Result) rethrows -> Result {
            try value.withUnsafeMutableBytes { (bytes: Swift.UnsafeMutableRawBufferPointer) in
                let data = bytes.bindMemory(to: Swift.UInt8.self)
                return try body(polyglue_mutable_bytes_view(data: data.baseAddress, size: Swift.UInt64(data.count)))
            }
        }

        package static func text(_ view: polyglue_bytes_view) throws -> Swift.String {
            let bytes = try checkedBuffer(view)

            // Decoding replaces invalid UTF-8, so text that reads back as other bytes was invalid. The initializer that validates needs macOS 15 and iOS 18.
            let value = Swift.String(decoding: bytes, as: Swift.UTF8.self)

            guard value.utf8.elementsEqual(bytes) else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return value
        }

        package static func bytes(_ view: polyglue_bytes_view) throws -> Foundation.Data {
            let bytes = try checkedBuffer(view)

            guard let address = bytes.baseAddress, !bytes.isEmpty else {
                return Foundation.Data()
            }

            return Foundation.Data(bytes: address, count: bytes.count)
        }

        // A Swift implementation receives the bytes of a view it was lent as its own Data, so nothing it keeps can outlive the caller's bytes.
        package static func buffer(_ view: polyglue_bytes_view) throws -> Foundation.Data {
            try buffer(view.data, Swift.Int(view.size))
        }

        package static func buffer(_ view: polyglue_mutable_bytes_view) throws -> Foundation.Data {
            try buffer(view.data, Swift.Int(view.size))
        }

        // Copies the Data a Swift implementation changed back into the caller's mutable view. A view keeps its size, so a different count fails.
        package static func writeBack(_ value: Foundation.Data, into view: polyglue_mutable_bytes_view) throws {
            guard value.count == Swift.Int(view.size) else {
                throw PolyGlueRuntimeError(.invalidArgument)
            }

            guard let target = view.data, !value.isEmpty else {
                return
            }

            value.copyBytes(to: target, count: value.count)
        }

        private static func buffer(_ address: Swift.UnsafePointer<Swift.UInt8>?, _ count: Swift.Int) throws -> Foundation.Data {
            guard count > 0 else {
                return Foundation.Data()
            }

            guard let address else {
                throw PolyGlueRuntimeError(.invalidArgument)
            }

            return Foundation.Data(bytes: address, count: count)
        }

        package static func text(_ owner: polyglue_token) throws -> Swift.String {
            try read(owner, kind: POLYGLUE_VALUE_UTF8) { cookie, view in
                PolyGlueSupport.Values.write(cookie, reading: view, decode: PolyGlueSupport.Values.text)
            }
        }

        package static func bytes(_ owner: polyglue_token) throws -> Foundation.Data {
            try read(owner, kind: POLYGLUE_VALUE_BYTES) { cookie, view in
                PolyGlueSupport.Values.write(cookie, reading: view, decode: PolyGlueSupport.Values.bytes)
            }
        }

        private static func checkedBuffer(_ view: polyglue_bytes_view) throws -> Swift.UnsafeBufferPointer<Swift.UInt8> {
            try PolyGlueSupport.Provider.check(polyglue_value_validate(POLYGLUE_VALUE_BYTES, view, nil))
            return Swift.UnsafeBufferPointer(start: view.data, count: Swift.Int(view.size))
        }

        private static func read<Result>(_ owner: polyglue_token, kind: polyglue_value_kind, reader: polyglue_value_reader) throws -> Result {
            var result: Result?
            let status = withUnsafeMutablePointer(to: &result) { pointer in
                polyglue_value_read(owner, kind, reader, pointer, nil)
            }
            try PolyGlueSupport.Provider.check(status)

            guard let result else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return result
        }

        private static func write<Result>(_ cookie: Swift.UnsafeMutableRawPointer?, reading view: polyglue_bytes_view, decode: (polyglue_bytes_view) throws -> Result) -> polyglue_status {
            guard let cookie else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            do {
                let value = try decode(view)
                cookie.assumingMemoryBound(to: Swift.Optional<Result>.self).pointee = value
                return POLYGLUE_OK
            } catch let error as PolyGlueRuntimeError {
                return error.code
            } catch {
                return POLYGLUE_INVALID_DESCRIPTOR
            }
        }
    }
}
