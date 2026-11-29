final class PolyGlueProviderStorage<Provider: Swift.Sendable, Table> {
    let provider: Provider
    private let storage: UnsafeMutablePointer<Table>

    var table: UnsafePointer<Table> { UnsafePointer(storage) }

    init(provider: Provider, table: Table) {
        self.provider = provider
        storage = .allocate(capacity: 1)
        storage.initialize(to: table)
    }

    deinit {
        storage.deinitialize(count: 1)
        storage.deallocate()
    }

    static func fromCookie(_ cookie: UnsafeMutableRawPointer) -> Provider {
        Unmanaged<Self>.fromOpaque(cookie).takeUnretainedValue().provider
    }
}

func polyglueDestroySwiftProvider(_ cookie: UnsafeMutableRawPointer?) {
    if let cookie {
        Unmanaged<AnyObject>.fromOpaque(cookie).release()
    }
}
