package polyglue.support

/**
 * Names an implementation without keeping it alive (section 12).
 *
 * [lock] returns the implementation while some owner still holds it, or null after its last owner has gone. The collector releases the weak ticket once nothing refers to it, and [release] releases it at once.
 */
public class PolyGlueWeakRef<T : Any> private constructor(private val handle: PolyGlueHandle?, private val open: (LongArray) -> T) {
    /** Whether this reference names no implementation at all. */
    public val isEmpty: Boolean
        get() = handle == null

    /** The implementation while it lives, or null after its last owner has gone. */
    public fun lock(): T? {
        val weak = handle?.borrow() ?: return null
        val owner = LongArray(4)
        val present = LongArray(1)
        PolyGlueRuntimeError.check(nativeUpgrade(weak, owner, present))

        if (present[0] == 0L) {
            return null
        }

        return open(owner)
    }

    /** Releases the weak ticket at once. A second call does nothing, and a later use fails with a stale handle. The implementation is not affected. */
    public fun release() {
        handle?.release()
    }

    // An empty reference crosses as an empty token, which native code reads as no implementation.
    internal fun borrow(): LongArray = handle?.borrow() ?: LongArray(4)

    // A new weak ticket for a native caller, which owns it from then on, so this reference stays usable.
    internal fun transfer(): LongArray {
        val weak = handle?.borrow() ?: return LongArray(4)
        val output = LongArray(4)
        PolyGlueRuntimeError.check(nativeRetain(weak, output))
        return output
    }

    internal companion object {
        // Only a reference that crosses as a native provider can be weakened. A Kotlin implementation has no native owner, so it fails with an invalid argument error.
        internal fun <T : Any> weaken(value: T, open: (LongArray) -> T): PolyGlueWeakRef<T> {
            if (value !is PolyGlueReference) {
                throw PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument)
            }

            val owner = value.owner.borrow()
            return PolyGlueWeakRef(PolyGlueHandle.acquire(::nativeRelease) { weak -> nativeWeaken(owner, weak) }, open)
        }

        // Takes over a weak ticket that native code returned. An empty ticket names no implementation.
        internal fun <T : Any> adopt(words: LongArray, offset: Int, open: (LongArray) -> T): PolyGlueWeakRef<T> {
            val weak = words.copyOfRange(offset, offset + 4)

            if (weak.all { word -> word == 0L }) {
                return PolyGlueWeakRef(null, open)
            }

            return PolyGlueWeakRef(PolyGlueHandle(weak, ::nativeRelease), open)
        }

        // Retains a weak ticket that native code lends a JVM implementation for one call, so the implementation may keep it.
        internal fun <T : Any> retained(words: LongArray, offset: Int, open: (LongArray) -> T): PolyGlueWeakRef<T> {
            val weak = words.copyOfRange(offset, offset + 4)

            if (weak.all { word -> word == 0L }) {
                return PolyGlueWeakRef(null, open)
            }

            return PolyGlueWeakRef(PolyGlueHandle.acquire(::nativeRelease) { retained -> nativeRetain(weak, retained) }, open)
        }

        // Inside a value, a JVM implementation retains the weak ticket its caller lent, and a caller adopts the weak ticket a native call returned.
        internal fun <T : Any> fromWords(words: LongArray, offset: Int, exchange: PolyGlueExchange, open: (LongArray) -> T): PolyGlueWeakRef<T> = if (exchange.implementation) retained(words, offset, open) else adopt(words, offset, open)

        // Inside a value, a caller lends its weak ticket for the call, and a JVM implementation transfers a new weak ticket that native code releases.
        internal fun toWords(value: PolyGlueWeakRef<*>, exchange: PolyGlueExchange): LongArray = if (exchange.implementation) value.transfer() else value.borrow()

        @JvmStatic
        private external fun nativeWeaken(owner: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeUpgrade(weak: LongArray, owner: LongArray, present: LongArray): Int

        @JvmStatic
        private external fun nativeRetain(weak: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(weak: LongArray): Int
    }
}
