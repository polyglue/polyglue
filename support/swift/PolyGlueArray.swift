import polyglue

extension PolyGlueSupport {
    package enum Arrays {
        package static func withView<Element, Output>(_ value: Swift.ContiguousArray<Element>, _ body: (polyglue_array_view) throws -> Output) rethrows -> Output {
            try value.withUnsafeBufferPointer { buffer in
                try body(view(buffer))
            }
        }

        package static func withView<Output>(_ value: Swift.ContiguousArray<Swift.Bool>, _ body: (polyglue_array_view) throws -> Output) rethrows -> Output {
            let bytes = Swift.ContiguousArray<Swift.UInt8>(value.lazy.map { $0 ? 1 : 0 })
            return try withView(bytes, body)
        }

        package static func withView<Element, Output>(_ value: [Element], _ body: (polyglue_array_view) throws -> Output) rethrows -> Output {
            try value.withUnsafeBufferPointer { buffer in
                try body(view(buffer))
            }
        }

        package static func withView<Output>(_ value: [Swift.Bool], _ body: (polyglue_array_view) throws -> Output) throws -> Output {
            guard Swift.UInt64(value.count) <= polyglue_value_default_limit() else {
                throw PolyGlueRuntimeError(.resourceExhausted)
            }

            let bytes = Swift.ContiguousArray<Swift.UInt8>(value.lazy.map { $0 ? 1 : 0 })
            return try withView(bytes, body)
        }

        package static func copy<Element>(_ view: polyglue_array_view, kind: polyglue_scalar_kind, as element: Element.Type) throws -> Swift.ContiguousArray<Element> {
            Swift.ContiguousArray(try checkedBuffer(view, kind: kind, as: element))
        }

        package static func booleans(_ view: polyglue_array_view) throws -> Swift.ContiguousArray<Swift.Bool> {
            let bytes = try checkedBuffer(view, kind: POLYGLUE_SCALAR_BOOL, as: Swift.UInt8.self)
            return Swift.ContiguousArray(bytes.lazy.map { $0 == 1 })
        }

        package static func copyList<Element>(_ view: polyglue_array_view, kind: polyglue_scalar_kind, as element: Element.Type) throws -> [Element] {
            Swift.Array(try checkedBuffer(view, kind: kind, as: element))
        }

        package static func booleanList(_ view: polyglue_array_view) throws -> [Swift.Bool] {
            let bytes = try checkedBuffer(view, kind: POLYGLUE_LIST_BOOL, as: Swift.UInt8.self)
            return bytes.map { $0 == 1 }
        }

        package static func read<Output>(_ owner: polyglue_token, kind: polyglue_scalar_kind, reader: polyglue_array_reader) throws -> Output {
            var result: Output?
            let status = Swift.withUnsafeMutablePointer(to: &result) { pointer in
                polyglue_array_read(owner, kind, reader, pointer, nil)
            }
            try PolyGlueSupport.Provider.check(status)

            guard let result else {
                throw PolyGlueRuntimeError(.invalidDescriptor)
            }

            return result
        }

        package static func write<Output>(_ cookie: Swift.UnsafeMutableRawPointer?, reading view: polyglue_array_view, decode: (polyglue_array_view) throws -> Output) -> polyglue_status {
            guard let cookie else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            do {
                let value = try decode(view)
                cookie.assumingMemoryBound(to: Swift.Optional<Output>.self).pointee = value
                return POLYGLUE_OK
            } catch let error as PolyGlueRuntimeError {
                return error.code
            } catch {
                return POLYGLUE_INVALID_DESCRIPTOR
            }
        }

        private static func checkedBuffer<Element>(_ view: polyglue_array_view, kind: polyglue_scalar_kind, as element: Element.Type) throws -> Swift.UnsafeBufferPointer<Element> {
            try PolyGlueSupport.Provider.check(polyglue_array_validate(kind, view, nil))
            let address = view.data.map { $0.assumingMemoryBound(to: element) }
            return Swift.UnsafeBufferPointer(start: address, count: Swift.Int(view.count))
        }

        private static func view<Element>(_ buffer: Swift.UnsafeBufferPointer<Element>) -> polyglue_array_view {
            polyglue_array_view(data: buffer.baseAddress.map { Swift.UnsafeRawPointer($0) }, count: Swift.UInt64(buffer.count))
        }
    }
}
