import PolyGlueNativeABI

final class PolyGlueAsyncCancellation: Swift.Sendable {
    let token: pg_token
    private let source: pg_token

    init(in context: pg_token) throws {
        var source = pg_token()
        try PolyGlueProvider.check(pg_cancel_source_create(context, &source))

        var token = pg_token()
        let status = pg_cancel_source_token(source, &token)

        guard status == PG_OK else {
            _ = pg_cancel_source_release(source)
            throw PolyGlueRuntimeError(status: status)
        }

        self.source = source
        self.token = token
    }

    deinit {
        precondition(pg_cancel_token_release(token) == PG_OK)
        precondition(pg_cancel_source_release(source) == PG_OK)
    }

    func request() {
        _ = pg_cancel_source_request(source)
    }
}
