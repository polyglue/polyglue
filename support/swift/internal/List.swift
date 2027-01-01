import polyglue

extension Bridge {
    package enum List<Element: Codec>: Codec {
        package static func read(_ native: polyglue_list) throws -> [Element.Value] {
            try Element.readItems(Element.items(native.items, native.count))
        }

        package static func write(_ value: [Element.Value], _ memory: Memory) throws -> polyglue_list {
            polyglue_list(items: try Element.writeItems(value, memory), count: UInt64(value.count))
        }
    }
}
