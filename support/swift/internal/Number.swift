extension Bridge {
    package enum Number<Value>: Codec {
        package static func read(_ native: Value) -> Value {
            native
        }

        package static func write(_ value: Value, _ memory: Memory) -> Value {
            value
        }

        package static func readItems(_ items: UnsafeBufferPointer<Value>) -> [Value] {
            Array(items)
        }

        package static func writeItems(_ values: some Collection<Value>, _ memory: Memory) -> UnsafePointer<Value>? {
            memory.copy(values)
        }
    }
}
