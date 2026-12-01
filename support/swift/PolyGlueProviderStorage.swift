extension PolyGlueSupport {
    final class ProviderStorage<Provider: Swift.Sendable, Table> {
        let provider: Provider
        private let storage: Swift.UnsafeMutablePointer<Table>

        var table: Swift.UnsafePointer<Table> { Swift.UnsafePointer(storage) }

        init(provider: Provider, table: Table) {
            self.provider = provider
            storage = .allocate(capacity: 1)
            storage.initialize(to: table)
        }

        deinit {
            storage.deinitialize(count: 1)
            storage.deallocate()
        }

        static func fromCookie(_ cookie: Swift.UnsafeMutableRawPointer) -> Provider {
            Swift.Unmanaged<Self>.fromOpaque(cookie).takeUnretainedValue().provider
        }
    }
}

func polyglueDestroySwiftProvider(_ cookie: Swift.UnsafeMutableRawPointer?) {
    if let cookie {
        Swift.Unmanaged<Swift.AnyObject>.fromOpaque(cookie).release()
    }
}
