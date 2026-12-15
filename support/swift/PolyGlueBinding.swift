import polyglue

/// Carries the provider a Swift implementation of a derived interface binds to when it crosses as one of its base interfaces. Only generated code creates and reads it.
public final class PolyGlueBinding {
    package let context: polyglue_token
    package var provider: PolyGlueSupport.Provider?

    package init(context: polyglue_token) {
        self.context = context
    }
}
