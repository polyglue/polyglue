extension PolyGlueSupport {
    package final class ProviderStorage<Provider: Swift.Sendable, Table> {
        package let provider: Provider
        private let storage: Swift.UnsafeMutablePointer<Table>

        package var table: Swift.UnsafePointer<Table> { Swift.UnsafePointer(storage) }

        package init(provider: Provider, table: Table) {
            self.provider = provider
            storage = .allocate(capacity: 1)
            storage.initialize(to: table)
        }

        deinit {
            storage.deinitialize(count: 1)
            storage.deallocate()
        }

        package static func fromCookie(_ cookie: Swift.UnsafeMutableRawPointer) -> Provider {
            Swift.Unmanaged<Self>.fromOpaque(cookie).takeUnretainedValue().provider
        }
    }
}

package func polyglueDestroySwiftProvider(_ cookie: Swift.UnsafeMutableRawPointer?) {
    if let cookie {
        Swift.Unmanaged<Swift.AnyObject>.fromOpaque(cookie).release()
    }
}
