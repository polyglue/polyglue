package polyglue.support

// Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result.
internal class PolyGlueExchange private constructor(internal val implementation: Boolean) {
    // The providers bound for the call, which the exchange releases once the call has returned.
    internal val lent = ArrayList<PolyGlueProvider>()

    // The references, data, tokens and values holding them that a caller passes. Holding them keeps their owner words reachable until the call returns, so the collector cannot release them during the call.
    internal val held = ArrayList<Any>()

    internal fun release() {
        lent.forEach { it.release() }
        lent.clear()
        held.clear()
    }

    internal companion object {
        internal fun caller(): PolyGlueExchange = PolyGlueExchange(false)

        internal fun implementation(): PolyGlueExchange = PolyGlueExchange(true)
    }
}
