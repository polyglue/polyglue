import polyglue

extension Bridge {
    /// A callback that is lent for one call.
    package enum Scoped<Callback: Reference> {
        package static func write(_ value: Callback.Value, _ memory: Memory) throws -> polyglue_token {
            let box = Box(value)
            memory.atEnd { box.value = nil }
            return try Callback.lend(box, memory)
        }
    }
}
