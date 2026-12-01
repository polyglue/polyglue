import polyglue

extension PolyGlueSupport {
    package final class AsyncCancellation: Swift.Sendable {
        package let token: polyglue_token
        private let source: polyglue_token

        package init(in context: polyglue_token) throws {
            var source = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_cancel_source_create(context, &source))

            var token = polyglue_token()
            let status = polyglue_cancel_source_token(source, &token)

            guard status == POLYGLUE_OK else {
                _ = polyglue_cancel_source_release(source)
                throw PolyGlueRuntimeError(code: status)
            }

            self.source = source
            self.token = token
        }

        deinit {
            precondition(polyglue_cancel_token_release(token) == POLYGLUE_OK)
            precondition(polyglue_cancel_source_release(source) == POLYGLUE_OK)
        }

        package func request() {
            _ = polyglue_cancel_source_request(source)
        }
    }
}
