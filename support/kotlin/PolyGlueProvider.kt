package polyglue.support

internal class PolyGlueProvider private constructor(private var owner: LongArray?) : AutoCloseable {
    override fun close() {
        val released = synchronized(this) {
            val previous = owner
            owner = null
            previous
        }

        if (released != null) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        owner ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    // Hands the owner token to native code, which releases it, so this object no longer owns it.
    internal fun transfer(): LongArray = synchronized(this) {
        val previous = owner ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
        owner = null
        previous
    }

    internal companion object {
        internal fun acquire(attach: (LongArray) -> Int): PolyGlueProvider {
            val token = LongArray(4)
            val provider = PolyGlueProvider(token)
            PolyGlueRuntimeError.check(attach(token))
            return provider
        }

        // Takes over an owner token that native code returned, such as the result of a call.
        internal fun adopt(words: LongArray, offset: Int): PolyGlueProvider = PolyGlueProvider(words.copyOfRange(offset, offset + 4))

        // Retains an owner token that native code lends only for the current call.
        internal fun retain(words: LongArray, offset: Int): PolyGlueProvider = acquire { owner -> nativeRetain(words.copyOfRange(offset, offset + 4), owner) }

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int

        @JvmStatic
        private external fun nativeRetain(borrowed: LongArray, retained: LongArray): Int
    }
}
