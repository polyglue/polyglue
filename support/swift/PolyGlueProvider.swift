import PolyGlueNativeABI

public final class PolyGlueProvider {
    private var owner: pg_token?

    public init(retaining token: pg_token) throws {
        var retained = pg_token()
        try Self.check(pg_provider_retain(token, &retained))
        owner = retained
    }

    init(taking token: pg_token) {
        owner = token
    }

    deinit {
        if let owner {
            precondition(pg_provider_release(owner) == PG_OK)
        }
    }

    public func close() throws {
        if let owner {
            self.owner = nil
            try Self.check(pg_provider_release(owner))
        }
    }

    public func retainNativeOwner() throws -> pg_token {
        let token = try borrow()
        var retained = pg_token()
        try Self.check(pg_provider_retain(token, &retained))
        return retained
    }

    func borrow() throws -> pg_token {
        guard let owner else {
            throw PolyGlueRuntimeError(status: PG_STALE_HANDLE)
        }

        return owner
    }

    static func check(_ status: pg_status) throws {
        if status != PG_OK {
            throw PolyGlueRuntimeError(status: status)
        }
    }
}
