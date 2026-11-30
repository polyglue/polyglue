import PolyGlueNativeABI

public final class PolyGlueProvider {
    private var owner: polyglue_token?

    public init(retaining token: polyglue_token) throws {
        var retained = polyglue_token()
        try Self.check(polyglue_provider_retain(token, &retained))
        owner = retained
    }

    init(taking token: polyglue_token) {
        owner = token
    }

    deinit {
        if let owner {
            precondition(polyglue_provider_release(owner) == POLYGLUE_OK)
        }
    }

    public func close() throws {
        if let owner {
            self.owner = nil
            try Self.check(polyglue_provider_release(owner))
        }
    }

    public func retainNativeOwner() throws -> polyglue_token {
        let token = try borrow()
        var retained = polyglue_token()
        try Self.check(polyglue_provider_retain(token, &retained))
        return retained
    }

    func borrow() throws -> polyglue_token {
        guard let owner else {
            throw PolyGlueRuntimeError(status: POLYGLUE_STALE_HANDLE)
        }

        return owner
    }

    static func check(_ status: polyglue_status) throws {
        if status != POLYGLUE_OK {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
