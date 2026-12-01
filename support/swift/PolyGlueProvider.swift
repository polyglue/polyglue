import PolyGlueNativeABI

final class PolyGlueProvider {
    private let owner: polyglue_token

    init(taking token: polyglue_token) {
        owner = token
    }

    deinit {
        precondition(polyglue_provider_release(owner) == POLYGLUE_OK)
    }

    func borrow() -> polyglue_token {
        owner
    }

    static func check(_ status: polyglue_status) throws {
        if status != POLYGLUE_OK {
            throw PolyGlueRuntimeError(code: status)
        }
    }
}
