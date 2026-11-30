import PolyGlueNativeABI

final class PolyGlueContextReference: Swift.Sendable {
    let token: polyglue_token

    init(of ticket: polyglue_token) throws {
        var reference = polyglue_token()
        try PolyGlueProvider.check(polyglue_context_reference(ticket, &reference))
        token = reference
    }

    deinit {
        precondition(polyglue_context_reference_release(token) == POLYGLUE_OK)
    }
}
