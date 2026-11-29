import PolyGlueNativeABI

final class PolyGlueAsyncNotification: Swift.Sendable {
    private let ready: @Sendable () -> Void

    private init(ready: @escaping @Sendable () -> Void) {
        self.ready = ready
    }

    static func wait<Output: Swift.Sendable>(for operation: pg_token, read: @escaping @Sendable (pg_token) throws -> Output) async throws -> Output {
        try await Swift.withCheckedThrowingContinuation { continuation in
            let root = Unmanaged.passRetained(PolyGlueAsyncNotification {
                let result = Swift.Result { try read(operation) }
                let released = pg_async_operation_release(operation)

                // A cancellation handler can notify inline while holding Swift task locks.
                Swift.Task {
                    if released == PG_OK {
                        continuation.resume(with: result)
                    } else {
                        continuation.resume(throwing: PolyGlueRuntimeError(status: released))
                    }
                }
            })
            let notify: pg_notify = { cookie in
                if let cookie {
                    Unmanaged<PolyGlueAsyncNotification>.fromOpaque(cookie).takeUnretainedValue().ready()
                }
            }
            let destroy: pg_notify = { cookie in
                if let cookie {
                    Unmanaged<PolyGlueAsyncNotification>.fromOpaque(cookie).release()
                }
            }
            var notification = pg_notification(data: root.toOpaque(), notify: notify, destroy: destroy)
            let status = pg_async_watch(operation, &notification)

            if status != PG_OK {
                root.release()
                _ = pg_async_operation_release(operation)
                continuation.resume(throwing: PolyGlueRuntimeError(status: status))
            }
        }
    }

    static func materialize<Output>(_ cookie: Swift.UnsafeMutableRawPointer?, read: () throws -> Output) -> pg_status {
        guard let cookie else {
            return PG_INVALID_ARGUMENT
        }

        do {
            let value = try read()
            cookie.assumingMemoryBound(to: Swift.Optional<Output>.self).pointee = value
            return PG_OK
        } catch let error as PolyGlueRuntimeError {
            return error.status
        } catch {
            return PG_INVALID_DESCRIPTOR
        }
    }

    static func check(_ status: pg_status) throws {
        if status == PG_CANCELLED {
            throw Swift.CancellationError()
        }

        try PolyGlueProvider.check(status)
    }
}
