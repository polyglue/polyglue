import polyglue

/// Owns the right to request cancellation of its token. Releasing a source does not cancel (section 13.3).
public final class PolyGlueCancellationSource: Swift.Sendable {
    private let handle: polyglue_token

    /// The token to pass to operations that declare a CancellationToken. It observes this source and cannot cancel.
    public let token: PolyGlueCancellationToken

    public init() throws {
        var source = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_cancel_source_create(try ServiceRegistry.context(), &source, nil))

        var token = polyglue_token()
        let status = polyglue_cancel_source_token(source, &token, nil)

        guard status == POLYGLUE_OK else {
            _ = polyglue_cancel_source_release(source, nil)
            throw PolyGlueRuntimeError(code: status)
        }

        handle = source
        self.token = PolyGlueCancellationToken(taking: token)
    }

    deinit {
        precondition(polyglue_cancel_source_release(handle, nil) == POLYGLUE_OK)
    }

    /// Requests cancellation once. Later requests change nothing.
    public func cancel() {
        precondition(polyglue_cancel_source_request(handle, nil) == POLYGLUE_OK)
    }

    /// Runs the body with a token that is cancelled when the current task is cancelled, so Swift task cancellation reaches operations that declare a CancellationToken.
    public static func withTaskCancellation<Output>(_ body: (PolyGlueCancellationToken) async throws -> Output) async throws -> Output {
        let source = try PolyGlueCancellationSource()

        return try await Swift.withTaskCancellationHandler {
            try await body(source.token)
        } onCancel: {
            source.cancel()
        }
    }
}
