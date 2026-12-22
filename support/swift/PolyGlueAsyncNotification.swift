import polyglue

extension PolyGlueSupport {
    package final class AsyncNotification: Swift.Sendable {
        private let ready: @Sendable () -> Swift.Void

        private init(ready: @escaping @Sendable () -> Swift.Void) {
            self.ready = ready
        }

        package static func wait<Output: Swift.Sendable>(for operation: polyglue_token, read: @escaping @Sendable (polyglue_token) throws -> Output) async throws -> Output {
            try await Swift.withCheckedThrowingContinuation { continuation in
                let root = Swift.Unmanaged.passRetained(PolyGlueSupport.AsyncNotification {
                    let result = Swift.Result { try read(operation) }
                    let released = polyglue_async_operation_release(operation, nil)

                    // A cancellation handler can notify inline while holding Swift task locks.
                    Swift.Task {
                        if released == POLYGLUE_OK {
                            continuation.resume(with: result)
                        } else {
                            continuation.resume(throwing: PolyGlueRuntimeError(code: released))
                        }
                    }
                })
                let notify: polyglue_notify = { cookie in
                    if let cookie {
                        Swift.Unmanaged<PolyGlueSupport.AsyncNotification>.fromOpaque(cookie).takeUnretainedValue().ready()
                    }
                }
                let destroy: polyglue_notify = { cookie in
                    if let cookie {
                        Swift.Unmanaged<PolyGlueSupport.AsyncNotification>.fromOpaque(cookie).release()
                    }
                }
                var notification = polyglue_notification(data: root.toOpaque(), notify: notify, destroy: destroy)
                let status = polyglue_async_watch(operation, &notification, nil)

                if status != POLYGLUE_OK {
                    root.release()
                    _ = polyglue_async_operation_release(operation, nil)
                    continuation.resume(throwing: PolyGlueRuntimeError(code: status))
                }
            }
        }

        package static func materialize<Output>(_ cookie: Swift.UnsafeMutableRawPointer?, read: () throws -> Output) -> polyglue_status {
            guard let cookie else {
                return POLYGLUE_INVALID_ARGUMENT
            }

            do {
                let value = try read()
                cookie.assumingMemoryBound(to: Swift.Optional<Output>.self).pointee = value
                return POLYGLUE_OK
            } catch let error as PolyGlueRuntimeError {
                return error.code
            } catch {
                return POLYGLUE_INVALID_DESCRIPTOR
            }
        }

        package static func check(_ status: polyglue_status) throws {
            if status == POLYGLUE_CANCELLED {
                throw Swift.CancellationError()
            }

            try PolyGlueSupport.Provider.check(status)
        }

        // A failed operation carries the details its provider published.
        package static func check(_ status: polyglue_status, details: Swift.OpaquePointer?) throws {
            if status == POLYGLUE_CANCELLED {
                _ = PolyGlueSupport.ErrorDetails.adopt(details)
                throw Swift.CancellationError()
            }

            try PolyGlueSupport.Provider.check(status, details: details)
        }
    }
}
