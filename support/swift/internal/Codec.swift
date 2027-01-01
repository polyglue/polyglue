import polyglue

extension Bridge {
    /// How the values of one type of the IDL cross between Swift and C.
    package protocol Codec: SendableMetatype {
        associatedtype Value
        associatedtype Native

        /// The size of the C value, which is 0 for a method without a result.
        static var size: UInt64 { get }

        /// Reads a value that the other side keeps.
        static func read(_ native: Native) throws -> Value

        /// Reads a value whose reference now belongs to Swift.
        static func take(_ native: Native) throws -> Value

        /// Writes a value that borrows from the memory of its call.
        static func write(_ value: Value, _ memory: Memory) throws -> Native

        /// Reads and writes the value of a variant or of a result, which is a pointer.
        static func payload(_ item: UnsafeRawPointer?) throws -> Value
        static func place(_ value: Value, _ memory: Memory) throws -> UnsafeRawPointer?

        static func readItems(_ items: UnsafeBufferPointer<Native>) throws -> [Value]
        static func writeItems(_ values: some Collection<Value>, _ memory: Memory) throws -> UnsafePointer<Native>?
    }
}

extension Bridge.Codec {
    package static var size: UInt64 {
        UInt64(MemoryLayout<Native>.stride)
    }

    package static func take(_ native: Native) throws -> Value {
        try read(native)
    }

    package static func payload(_ item: UnsafeRawPointer?) throws -> Value {
        guard let item else {
            throw PolyGlueRuntimeError(.invalidDescriptor)
        }

        return try read(item.assumingMemoryBound(to: Native.self).pointee)
    }

    package static func place(_ value: Value, _ memory: Bridge.Memory) throws -> UnsafeRawPointer? {
        UnsafeRawPointer(memory.copy(CollectionOfOne(try write(value, memory))))
    }

    package static func readItems(_ items: UnsafeBufferPointer<Native>) throws -> [Value] {
        try items.map(read)
    }

    package static func writeItems(_ values: some Collection<Value>, _ memory: Bridge.Memory) throws -> UnsafePointer<Native>? {
        memory.copy(try values.map { try write($0, memory) })
    }

    /// Reads a value that has an owner when it borrows from memory, and releases that owner.
    static func adopt(_ native: Native, _ owner: inout polyglue_token) throws -> Value {
        guard polyglue_value_is_empty(owner) == 0 else {
            return try take(native)
        }

        defer { polyglue_value_clear(&owner) }
        return try read(native)
    }

    static func items(_ items: UnsafeRawPointer?, _ count: UInt64) -> UnsafeBufferPointer<Native> {
        UnsafeBufferPointer(start: items?.assumingMemoryBound(to: Native.self), count: Int(count))
    }
}
