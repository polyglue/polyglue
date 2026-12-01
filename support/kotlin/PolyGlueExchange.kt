package polyglue.support

// Says how interface references cross one call. A caller lends its arguments and adopts its results, and an implementation retains its arguments and transfers its result.
internal class PolyGlueExchange private constructor(internal val implementation: Boolean) : AutoCloseable {
    internal val lent = ArrayList<AutoCloseable>()

    // Closes the providers lent for the call, once the call has returned.
    override fun close() {
        lent.forEach { it.close() }
        lent.clear()
    }

    internal companion object {
        internal fun caller(): PolyGlueExchange = PolyGlueExchange(false)

        internal fun implementation(): PolyGlueExchange = PolyGlueExchange(true)
    }
}
