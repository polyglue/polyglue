import polyglue

extension Bridge {
    package enum Set<Element: Codec>: Codec where Element.Value: Hashable {
        package static func read(_ native: polyglue_list) throws -> Swift.Set<Element.Value> {
            let value = Swift.Set(try Element.readItems(Element.items(native.items, native.count)))

            // Two texts can be one text for Swift, and then the set cannot hold both.
            guard value.count == Int(native.count) else {
                throw PolyGlueRuntimeError(.conversionFailed)
            }

            return value
        }

        package static func write(_ value: Swift.Set<Element.Value>, _ memory: Memory) throws -> polyglue_list {
            polyglue_list(items: try Element.writeItems(value, memory), count: UInt64(value.count))
        }
    }
}
