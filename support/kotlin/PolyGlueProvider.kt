package polyglue.support

// Owns one provider reference of the native runtime. The collector releases it once nothing refers to it, and release() releases it at once.
internal class PolyGlueProvider private constructor(private var words: LongArray?, private val owning: Boolean) {
    // The cleaner watches the owner words rather than this object, because every native call receives them as an argument, which keeps them reachable until the call returns.
    private var registration = if (owning) watch(words) else null

    // A second release does nothing, and a later call fails with a stale handle.
    internal fun release() {
        val released = take() ?: return

        if (owning) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        words ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    // Hands the owner token to native code, which releases it, so this object no longer owns it.
    internal fun transfer(): LongArray = take() ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)

    private fun take(): LongArray? = synchronized(this) {
        val previous = words
        words = null
        registration?.unregister()
        registration = null
        previous
    }

    internal companion object {
        internal fun acquire(attach: (LongArray) -> Int): PolyGlueProvider {
            val words = LongArray(4)
            PolyGlueRuntimeError.check(attach(words))
            return PolyGlueProvider(words, owning = true)
        }

        // Takes over an owner token that native code returned, such as the result of a call.
        internal fun adopt(words: LongArray, offset: Int): PolyGlueProvider = PolyGlueProvider(words.copyOfRange(offset, offset + 4), owning = true)

        // Borrows a lease that native code grants for one call. The runtime ends the lease, so releasing it releases nothing.
        internal fun lease(words: LongArray, offset: Int): PolyGlueProvider = PolyGlueProvider(words.copyOfRange(offset, offset + 4), owning = false)

        // Retains an owner token that native code lends only for the current call.
        internal fun retain(words: LongArray, offset: Int): PolyGlueProvider = acquire { owner -> nativeRetain(words.copyOfRange(offset, offset + 4), owner) }

        // The action releases a copy of the words, so the registration never keeps them reachable. Nothing can receive a failure once the collector releases a reference, so its status is not reported.
        private fun watch(words: LongArray?): PolyGlueCleaner.Registration? {
            val owned = words ?: return null
            val copy = owned.copyOf()
            return PolyGlueCleaner.register(owned) { nativeRelease(copy) }
        }

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int

        @JvmStatic
        private external fun nativeRetain(borrowed: LongArray, retained: LongArray): Int
    }
}
