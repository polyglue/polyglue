import PolyGlueNativeABI

enum PolyGlueArray {
    static func withView<Element, Output>(_ value: Swift.ContiguousArray<Element>, _ body: (pg_array_view) throws -> Output) rethrows -> Output {
        try value.withUnsafeBufferPointer { buffer in
            try body(view(buffer))
        }
    }

    static func withView<Output>(_ value: Swift.ContiguousArray<Swift.Bool>, _ body: (pg_array_view) throws -> Output) rethrows -> Output {
        let bytes = Swift.ContiguousArray<Swift.UInt8>(value.lazy.map { $0 ? 1 : 0 })
        return try withView(bytes, body)
    }

    static func withView<Element, Output>(_ value: [Element], _ body: (pg_array_view) throws -> Output) rethrows -> Output {
        try value.withUnsafeBufferPointer { buffer in
            try body(view(buffer))
        }
    }

    static func withView<Output>(_ value: [Swift.Bool], _ body: (pg_array_view) throws -> Output) throws -> Output {
        guard Swift.UInt64(value.count) <= pg_value_default_limit() else {
            throw PolyGlueRuntimeError(status: PG_RESOURCE_EXHAUSTED)
        }

        let bytes = Swift.ContiguousArray<Swift.UInt8>(value.lazy.map { $0 ? 1 : 0 })
        return try withView(bytes, body)
    }

    static func copy<Element>(_ view: pg_array_view, kind: pg_scalar_kind, as element: Element.Type) throws -> Swift.ContiguousArray<Element> {
        Swift.ContiguousArray(try checkedBuffer(view, kind: kind, as: element))
    }

    static func booleans(_ view: pg_array_view) throws -> Swift.ContiguousArray<Swift.Bool> {
        let bytes = try checkedBuffer(view, kind: PG_SCALAR_BOOL, as: Swift.UInt8.self)
        return Swift.ContiguousArray(bytes.lazy.map { $0 == 1 })
    }

    static func copyList<Element>(_ view: pg_array_view, kind: pg_scalar_kind, as element: Element.Type) throws -> [Element] {
        Swift.Array(try checkedBuffer(view, kind: kind, as: element))
    }

    static func booleanList(_ view: pg_array_view) throws -> [Swift.Bool] {
        let bytes = try checkedBuffer(view, kind: PG_LIST_BOOL, as: Swift.UInt8.self)
        return bytes.map { $0 == 1 }
    }

    static func read<Output>(_ owner: pg_token, kind: pg_scalar_kind, reader: pg_array_reader) throws -> Output {
        var result: Output?
        let status = Swift.withUnsafeMutablePointer(to: &result) { pointer in
            pg_array_read(owner, kind, reader, pointer)
        }
        try PolyGlueProvider.check(status)

        guard let result else {
            throw PolyGlueRuntimeError(status: PG_INVALID_DESCRIPTOR)
        }

        return result
    }

    static func write<Output>(_ cookie: Swift.UnsafeMutableRawPointer?, reading view: pg_array_view, decode: (pg_array_view) throws -> Output) -> pg_status {
        guard let cookie else {
            return PG_INVALID_ARGUMENT
        }

        do {
            let value = try decode(view)
            cookie.assumingMemoryBound(to: Swift.Optional<Output>.self).pointee = value
            return PG_OK
        } catch let error as PolyGlueRuntimeError {
            return error.status
        } catch {
            return PG_INVALID_DESCRIPTOR
        }
    }

    private static func checkedBuffer<Element>(_ view: pg_array_view, kind: pg_scalar_kind, as element: Element.Type) throws -> Swift.UnsafeBufferPointer<Element> {
        try PolyGlueProvider.check(pg_array_validate(kind, view))
        let address = view.data.map { $0.assumingMemoryBound(to: element) }
        return Swift.UnsafeBufferPointer(start: address, count: Swift.Int(view.count))
    }

    private static func view<Element>(_ buffer: Swift.UnsafeBufferPointer<Element>) -> pg_array_view {
        pg_array_view(data: buffer.baseAddress.map { Swift.UnsafeRawPointer($0) }, count: Swift.UInt64(buffer.count))
    }
}
