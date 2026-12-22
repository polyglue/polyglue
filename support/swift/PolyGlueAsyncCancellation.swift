import polyglue

extension PolyGlueSupport {
    package final class AsyncCancellation: Swift.Sendable {
        package let token: polyglue_token
        private let source: polyglue_token

        package init(in context: polyglue_token) throws {
            var source = polyglue_token()
            try PolyGlueSupport.Provider.check(polyglue_cancel_source_create(context, &source, nil))

            var token = polyglue_token()
            let status = polyglue_cancel_source_token(source, &token, nil)

            guard status == POLYGLUE_OK else {
                _ = polyglue_cancel_source_release(source, nil)
                throw PolyGlueRuntimeError(code: status)
            }

            self.source = source
            self.token = token
        }

        deinit {
            precondition(polyglue_cancel_token_release(token, nil) == POLYGLUE_OK)
            precondition(polyglue_cancel_source_release(source, nil) == POLYGLUE_OK)
        }

        package func request() {
            _ = polyglue_cancel_source_request(source, nil)
        }
    }
}
