package polyglue.support

// Owns the words of one native token. The collector releases an owning handle once nothing refers to its words, and release() releases it at once. A lease has no release function, because the runtime ends it.
internal class PolyGlueHandle(words: LongArray, private val nativeRelease: ((LongArray) -> Int)?) {
    private var words: LongArray? = words

    // The cleaner watches the words rather than the object that owns this handle, because every native call receives them as an argument, which keeps them reachable until the call returns.
    private var registration = nativeRelease?.let { release -> watch(words, release) }

    // A second release does nothing, and a later call fails with a stale handle.
    internal fun release() {
        val released = take() ?: return

        if (nativeRelease != null) {
            PolyGlueRuntimeError.check(nativeRelease.invoke(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        words ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    // Hands the owner token to native code, which releases it, so this handle no longer owns it.
    internal fun transfer(): LongArray = take() ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)

    private fun take(): LongArray? = synchronized(this) {
        val previous = words
        words = null
        registration?.unregister()
        registration = null
        previous
    }

    internal companion object {
        // Fills new owner words through the native call and owns them once it succeeds.
        internal fun acquire(release: (LongArray) -> Int, create: (LongArray) -> Int): PolyGlueHandle {
            val words = LongArray(4)
            PolyGlueRuntimeError.check(create(words))
            return PolyGlueHandle(words, release)
        }

        // The action releases a copy of the words, so the registration never keeps them reachable. Nothing can receive a failure once the collector releases a token, so its status is not reported.
        private fun watch(words: LongArray, release: (LongArray) -> Int): PolyGlueCleaner.Registration {
            val copy = words.copyOf()
            return PolyGlueCleaner.register(words) { release(copy) }
        }
    }
}
