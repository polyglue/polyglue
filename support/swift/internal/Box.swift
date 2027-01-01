import polyglue

extension Bridge {
    /// Holds a Swift object or closure for the other languages. A closure that is lent for one call leaves its box when the call ends.
    package final class Box<Value>: @unchecked Sendable {
        var value: Value?

        init(_ value: Value) {
            self.value = value
        }

        static func open(_ cookie: UnsafeMutableRawPointer?) throws -> Value {
            guard let cookie, let value = Unmanaged<Box>.fromOpaque(cookie).takeUnretainedValue().value else {
                throw PolyGlueRuntimeError(.staleHandle)
            }

            return value
        }
    }
}
