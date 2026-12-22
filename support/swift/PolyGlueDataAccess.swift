import polyglue

extension PolyGlueSupport {
    // Runs a Swift body inside the runtime's read or write lease. The C reader calls back with the cookie, so the body never escapes the call.
    package final class DataAccess {
        private let run: (polyglue_mutable_bytes_view) throws -> Swift.Void
        private var failure: (any Swift.Error)?

        private init(_ run: @escaping (polyglue_mutable_bytes_view) throws -> Swift.Void) {
            self.run = run
        }

        package static func read<Output>(_ owner: polyglue_token, _ body: (Swift.UnsafeRawBufferPointer) throws -> Output) throws -> Output {
            try withoutActuallyEscaping(body) { body in
                var output: Output?

                let access = DataAccess { view in
                    output = try body(Swift.UnsafeRawBufferPointer(start: view.data, count: Swift.Int(view.size)))
                }

                let status = withExtendedLifetime(access) {
                    polyglue_data_read(owner, { cookie, view in
                        DataAccess.enter(cookie, polyglue_mutable_bytes_view(data: Swift.UnsafeMutablePointer(mutating: view.data), size: view.size))
                    }, Swift.Unmanaged.passUnretained(access).toOpaque(), nil)
                }

                return try access.finish(status, output)
            }
        }

        package static func write<Output>(_ owner: polyglue_token, _ body: (Swift.UnsafeMutableRawBufferPointer) throws -> Output) throws -> Output {
            try withoutActuallyEscaping(body) { body in
                var output: Output?

                let access = DataAccess { view in
                    output = try body(Swift.UnsafeMutableRawBufferPointer(start: view.data, count: Swift.Int(view.size)))
                }

                let status = withExtendedLifetime(access) {
                    polyglue_data_write(owner, { cookie, view in
                        DataAccess.enter(cookie, view)
                    }, Swift.Unmanaged.passUnretained(access).toOpaque(), nil)
                }

                return try access.finish(status, output)
            }
        }

        private static func enter(_ cookie: Swift.UnsafeMutableRawPointer?, _ view: polyglue_mutable_bytes_view) -> polyglue_status {
            guard let cookie else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            let access = Swift.Unmanaged<DataAccess>.fromOpaque(cookie).takeUnretainedValue()

            do {
                try access.run(view)
                return POLYGLUE_OK
            } catch {
                access.failure = error
                return POLYGLUE_PROVIDER_FAILED
            }
        }

        // A failure of the body is reported as itself, not as the status the runtime saw.
        private func finish<Output>(_ status: polyglue_status, _ output: Output?) throws -> Output {
            if let failure {
                throw failure
            }

            try PolyGlueSupport.Provider.check(status)

            guard let output else {
                throw PolyGlueRuntimeError(.internalError)
            }

            return output
        }
    }
}
