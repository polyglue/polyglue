import polyglue

extension Bridge {
    /// Runs a closure on shared bytes while the runtime keeps them in place.
    package final class Access {
        private let body: (UnsafeMutableRawBufferPointer) throws -> Void
        private var failure: (any Error)?

        private init(_ body: @escaping (UnsafeMutableRawBufferPointer) throws -> Void) {
            self.body = body
        }

        static func run<Output>(_ body: (UnsafeMutableRawBufferPointer) throws -> Output, _ call: (UnsafeMutableRawPointer, Details) -> polyglue_status) throws -> Output {
            try withoutActuallyEscaping(body) { body in
                var output: Output?
                let access = Access { output = try body($0) }

                try withExtendedLifetime(access) {
                    do {
                        try Bridge.check { call(Unmanaged.passUnretained(access).toOpaque(), $0) }
                    } catch {
                        // The error of the closure is the one its caller knows.
                        throw access.failure ?? error
                    }
                }

                guard let output else {
                    throw PolyGlueRuntimeError(.internalError)
                }

                return output
            }
        }

        static func enter(_ cookie: UnsafeMutableRawPointer?, _ bytes: UnsafeMutableRawBufferPointer) -> polyglue_status {
            guard let cookie else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            let access = Unmanaged<Access>.fromOpaque(cookie).takeUnretainedValue()

            do {
                try access.body(bytes)
                return POLYGLUE_OK
            } catch {
                access.failure = error
                return POLYGLUE_PROVIDER_FAILED
            }
        }
    }
}
