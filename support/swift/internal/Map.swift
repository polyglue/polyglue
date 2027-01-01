import polyglue

extension Bridge {
    package enum Map<Key: Codec, Element: Codec>: Codec where Key.Value: Hashable {
        package static func read(_ native: polyglue_map) throws -> [Key.Value: Element.Value] {
            let keys = try Key.readItems(Key.items(native.keys, native.count))
            let values = try Element.readItems(Element.items(native.values, native.count))

            // Two texts can be one text for Swift, and then the dictionary cannot hold both.
            return try Dictionary(zip(keys, values)) { _, _ in throw PolyGlueRuntimeError(.conversionFailed) }
        }

        package static func write(_ value: [Key.Value: Element.Value], _ memory: Memory) throws -> polyglue_map {
            polyglue_map(keys: try Key.writeItems(value.keys, memory), values: try Element.writeItems(value.values, memory), count: UInt64(value.count))
        }
    }
}
