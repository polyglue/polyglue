import polyglue

/// Observes cooperative cancellation. Holding or passing a token never cancels anything, because only its source can (section 13.3).
public final class PolyGlueCancellationToken: Swift.Sendable {
    private let handle: polyglue_token

    package init(taking token: polyglue_token) {
        handle = token
    }

    // Native code lends a token only for the current call, so a token that outlives the call retains it.
    package init(retaining token: polyglue_token) throws {
        var retained = polyglue_token()
        try PolyGlueSupport.Provider.check(polyglue_cancel_token_retain(token, &retained, nil))
        handle = retained
    }

    deinit {
        precondition(polyglue_cancel_token_release(handle, nil) == POLYGLUE_OK)
    }

    /// Whether the source of this token has requested cancellation. The request is sticky.
    public var isCancellationRequested: Swift.Bool {
        get throws {
            var requested: Swift.UInt8 = 0
            try PolyGlueSupport.Provider.check(polyglue_cancel_token_requested(handle, &requested, nil))
            return requested != 0
        }
    }

    package func borrow() -> polyglue_token {
        handle
    }
}
