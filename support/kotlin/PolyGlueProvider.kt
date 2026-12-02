package polyglue.support

// Owns one provider reference of the native runtime. The collector releases it once nothing refers to it, and release() releases it at once.
internal class PolyGlueProvider private constructor(private val handle: PolyGlueHandle) {
    // A second release does nothing, and a later call fails with a stale handle.
    internal fun release() {
        handle.release()
    }

    internal fun borrow(): LongArray = handle.borrow()

    // Hands the owner token to native code, which releases it, so this object no longer owns it.
    internal fun transfer(): LongArray = handle.transfer()

    internal companion object {
        internal fun acquire(attach: (LongArray) -> Int): PolyGlueProvider = PolyGlueProvider(PolyGlueHandle.acquire(::nativeRelease, attach))

        // Takes over an owner token that native code returned, such as the result of a call.
        internal fun adopt(words: LongArray, offset: Int): PolyGlueProvider = PolyGlueProvider(PolyGlueHandle(words.copyOfRange(offset, offset + 4), ::nativeRelease))

        // Borrows a lease that native code grants for one call. The runtime ends the lease, so releasing it releases nothing.
        internal fun lease(words: LongArray, offset: Int): PolyGlueProvider = PolyGlueProvider(PolyGlueHandle(words.copyOfRange(offset, offset + 4), null))

        // Retains an owner token that native code lends only for the current call.
        internal fun retain(words: LongArray, offset: Int): PolyGlueProvider = acquire { owner -> nativeRetain(words.copyOfRange(offset, offset + 4), owner) }

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int

        @JvmStatic
        private external fun nativeRetain(borrowed: LongArray, retained: LongArray): Int
    }
}
