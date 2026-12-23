extension PolyGlueSupport {
    // Every generated proxy and call-only class holds the reference it calls, so lending one passes that reference on instead of binding a new provider.
    package protocol ProviderBacked: Swift.AnyObject {
        var polyglueProvider: PolyGlueSupport.Provider { get }
    }
}
