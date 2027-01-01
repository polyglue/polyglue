extension Bridge {
    package enum Optional<Payload: Codec>: Codec {
        package static func read(_ native: UnsafePointer<Payload.Native>?) throws -> Payload.Value? {
            try native.map { try Payload.read($0.pointee) }
        }

        package static func write(_ value: Payload.Value?, _ memory: Memory) throws -> UnsafePointer<Payload.Native>? {
            try value.flatMap { memory.copy(CollectionOfOne(try Payload.write($0, memory))) }
        }
    }
}
