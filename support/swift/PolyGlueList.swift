import Foundation
import PolyGlueNativeABI

enum PolyGlueList {
    static func withView<Output>(_ values: [Swift.String], _ body: (pg_list_view) throws -> Output) throws -> Output {
        try withView(values, bytes: { $0.utf8 }, body)
    }

    static func withView<Output>(_ values: [Foundation.Data], _ body: (pg_list_view) throws -> Output) throws -> Output {
        try withView(values, bytes: { $0 }, body)
    }

    static func copy<Element>(_ view: pg_list_view, kind: pg_list_kind, decode: (pg_bytes_view) throws -> Element) throws -> [Element] {
        try PolyGlueProvider.check(pg_list_validate(kind, view))
        let elements = Swift.UnsafeBufferPointer(start: view.elements, count: Swift.Int(view.count))
        return try elements.map(decode)
    }

    static func read<Element>(_ owner: pg_token, kind: pg_list_kind, reader: pg_list_reader) throws -> [Element] {
        var result: [Element]?
        let status = Swift.withUnsafeMutablePointer(to: &result) { pointer in
            pg_list_read(owner, kind, reader, pointer)
        }
        try PolyGlueProvider.check(status)

        guard let result else {
            throw PolyGlueRuntimeError(status: PG_INVALID_DESCRIPTOR)
        }

        return result
    }

    static func write<Element>(_ cookie: Swift.UnsafeMutableRawPointer?, reading access: Swift.OpaquePointer?, decode: (pg_bytes_view) throws -> Element) -> pg_status {
        guard let cookie, let access else {
            return PG_INVALID_ARGUMENT
        }

        do {
            var result: [Element] = []
            let count = pg_list_count(access)
            result.reserveCapacity(Swift.Int(count))

            for index in 0..<count {
                var view = pg_bytes_view()
                try PolyGlueProvider.check(pg_list_get(access, index, &view))
                result.append(try decode(view))
            }

            cookie.assumingMemoryBound(to: Swift.Optional<[Element]>.self).pointee = result
            return PG_OK
        } catch let error as PolyGlueRuntimeError {
            return error.status
        } catch {
            return PG_INVALID_DESCRIPTOR
        }
    }

    private static func withView<Element, Bytes: Swift.Collection, Output>(_ values: [Element], bytes: (Element) -> Bytes, _ body: (pg_list_view) throws -> Output) throws -> Output where Bytes.Element == Swift.UInt8 {
        var limit: Swift.UInt64 = 0
        let count = Swift.UInt64(values.count)
        try PolyGlueProvider.check(pg_list_payload_limit(count, &limit))
        var size = 0

        for value in values {
            let length = bytes(value).count
            guard Swift.UInt64(length) <= limit - Swift.UInt64(size) else {
                throw PolyGlueRuntimeError(status: PG_RESOURCE_EXHAUSTED)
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
                return pg_bytes_view(data: data, size: Swift.UInt64(length))
            }
            return try elements.withUnsafeBufferPointer { descriptors in
                try body(pg_list_view(elements: descriptors.baseAddress, count: count))
            }
        }
    }
}
