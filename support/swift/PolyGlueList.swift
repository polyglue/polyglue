import Foundation
import polyglue

extension PolyGlueSupport {
    package enum Lists {
        package static func withView<Output>(_ values: [Swift.String], _ body: (polyglue_list_view) throws -> Output) throws -> Output {
            try withView(values, bytes: { $0.utf8 }, body)
        }

        package static func withView<Output>(_ values: [Foundation.Data], _ body: (polyglue_list_view) throws -> Output) throws -> Output {
            try withView(values, bytes: { $0 }, body)
        }

        package static func copy<Element>(_ view: polyglue_list_view, kind: polyglue_list_kind, decode: (polyglue_bytes_view) throws -> Element) throws -> [Element] {
            try PolyGlueSupport.Provider.check(polyglue_list_validate(kind, view, nil))
            let elements = Swift.UnsafeBufferPointer(start: view.elements, count: Swift.Int(view.count))
            return try elements.map(decode)
        }

        package static func read<Element>(_ owner: polyglue_token, kind: polyglue_list_kind, reader: polyglue_list_reader) throws -> [Element] {
            var result: [Element]?
            let status = Swift.withUnsafeMutablePointer(to: &result) { pointer in
                polyglue_list_read(owner, kind, reader, pointer, nil)
            }
            try PolyGlueSupport.Provider.check(status)

            guard let result else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return result
        }

        package static func write<Element>(_ cookie: Swift.UnsafeMutableRawPointer?, reading access: Swift.OpaquePointer?, decode: (polyglue_bytes_view) throws -> Element) -> polyglue_status {
            guard let cookie, let access else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            do {
                var result: [Element] = []
                let count = polyglue_list_count(access)
                result.reserveCapacity(Swift.Int(count))

                for index in 0..<count {
                    var view = polyglue_bytes_view()
                    try PolyGlueSupport.Provider.check(polyglue_list_get(access, index, &view, nil))
                    result.append(try decode(view))
                }

                cookie.assumingMemoryBound(to: Swift.Optional<[Element]>.self).pointee = result
                return POLYGLUE_OK
            } catch let error as PolyGlueRuntimeError {
                return error.code
            } catch {
                return POLYGLUE_INVALID_DESCRIPTOR
            }
        }

        private static func withView<Element, Bytes: Swift.Collection, Output>(_ values: [Element], bytes: (Element) -> Bytes, _ body: (polyglue_list_view) throws -> Output) throws -> Output where Bytes.Element == Swift.UInt8 {
            var limit: Swift.UInt64 = 0
            let count = Swift.UInt64(values.count)
            try PolyGlueSupport.Provider.check(polyglue_list_payload_limit(count, &limit, nil))
            var size = 0

            for value in values {
                let length = bytes(value).count
                guard Swift.UInt64(length) <= limit - Swift.UInt64(size) else {
                    throw PolyGlueRuntimeError(.resourceExhausted)
                }
                size += length
            }

            var payload: Swift.ContiguousArray<Swift.UInt8> = []
            payload.reserveCapacity(size)

            for value in values {
                payload.append(contentsOf: bytes(value))
            }

            return try payload.withUnsafeBufferPointer { buffer in
                var offset = 0
                let elements = values.map { value in
                    let length = bytes(value).count
                    let data = length == 0 ? nil : buffer.baseAddress?.advanced(by: offset)
                    offset += length
                    return polyglue_bytes_view(data: data, size: Swift.UInt64(length))
                }
                return try elements.withUnsafeBufferPointer { descriptors in
                    try body(polyglue_list_view(elements: descriptors.baseAddress, count: count))
                }
            }
        }
    }
}
