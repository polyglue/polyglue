package polyglue.support

/** Carries the provider an implementation of a derived interface binds to when it crosses as a base interface. Only generated code creates and reads it. */
public class PolyGlueBinding internal constructor(internal val context: PolyGlueContext) {
    internal var provider: PolyGlueProvider? = null

    // An override of polyglueProvide that binds nothing breaks the crossing, so it fails instead of binding a narrower interface.
    internal fun take(): PolyGlueProvider = provider ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidState)
}
