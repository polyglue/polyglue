package polyglue.support

/**
 * Owns one reference to shared native bytes (section 12).
 *
 * Passing it to a DataRef, DataView or MutableDataView parameter never copies the bytes: native code reads or writes them in place under a scoped lease for the call. A JVM ByteArray lives on a movable heap, so it enters and leaves only through an explicit copy.
 *
 * The collector releases the reference once nothing refers to it, and [release] releases it at once.
 */
public class PolyGlueData private constructor(private val handle: PolyGlueHandle) {
    /** The number of bytes. */
    public val size: Long
        get() {
            val output = LongArray(1)
            PolyGlueRuntimeError.check(nativeSize(borrow(), output))
            return output[0]
        }

    /** A reference to a range of the same storage, so the bytes are not copied. */
    public fun slice(offset: Long, length: Long): PolyGlueData {
        val borrowed = borrow()
        return owning { slice -> nativeSlice(borrowed, offset, length, slice) }
    }

    /** An explicit copy of the bytes into an independent ByteArray. */
    public fun toByteArray(): ByteArray {
        val output = arrayOfNulls<ByteArray>(1)
        PolyGlueRuntimeError.check(nativeRead(borrow(), output))
        return output[0] ?: throw PolyGlueRuntimeError(PolyGlueStatus.InternalError)
    }

    /** Copies the bytes into the storage at an offset. Bytes past the end fail with an invalid argument, and bytes another owner also holds are read-only and fail with an invalid state. */
    @JvmOverloads
    public fun write(bytes: ByteArray, offset: Long = 0) {
        PolyGlueRuntimeError.check(nativeWrite(borrow(), offset, bytes))
    }

    /** Releases this reference at once. A second call does nothing, and a later use fails with a stale handle. The storage lives on while a slice or native code still refers to it. */
    public fun release() {
        handle.release()
    }

    internal fun borrow(): LongArray = handle.borrow()

    // A new owner token for a native caller, which owns it from then on, so this reference stays usable.
    internal fun transfer(): LongArray {
        val output = LongArray(4)
        PolyGlueRuntimeError.check(nativeRetain(borrow(), output))
        return output
    }

    public companion object {
        /** New zero-filled storage of the given size, owned by the process runtime. */
        @JvmStatic
        public fun allocate(size: Long): PolyGlueData = owning { owner -> nativeAllocate(ServiceRegistry.context.token, size, owner) }

        /** An explicit snapshot of the bytes. The runtime counts it as one copy. */
        @JvmStatic
        public fun copyOf(bytes: ByteArray): PolyGlueData = owning { owner -> nativeCopy(ServiceRegistry.context.token, bytes, owner) }

        /** The copies the runtime has made since the process started, and their total size in bytes, in that order. */
        @JvmStatic
        public fun copyCount(): LongArray {
            PolyGlueBinary.load()
            val output = LongArray(2)
            nativeCopyCount(output)
            return output
        }

        // Adopts an owner token that native code transferred, such as a DataRef result.
        internal fun adopt(words: LongArray, offset: Int): PolyGlueData = PolyGlueData(PolyGlueHandle(words.copyOfRange(offset, offset + 4), ::nativeRelease))

        // Borrows a view native code lent a JVM implementation. The view ends when the call returns, so a later use fails with a stale handle.
        internal fun borrowed(words: LongArray, offset: Int): PolyGlueData = PolyGlueData(PolyGlueHandle(words.copyOfRange(offset, offset + 4), null))

        // Retains a DataRef native code lent a JVM implementation, so the implementation may keep it after its call.
        internal fun retained(words: LongArray, offset: Int): PolyGlueData = owning { owner -> nativeRetain(words.copyOfRange(offset, offset + 4), owner) }

        // Inside a value, a JVM implementation retains the bytes its caller lent, and a caller adopts the bytes a native call returned.
        internal fun fromWords(words: LongArray, offset: Int, exchange: PolyGlueExchange): PolyGlueData = if (exchange.implementation) retained(words, offset) else adopt(words, offset)

        // Inside a value, a caller lends its bytes for the call, and a JVM implementation transfers a new owner that native code releases.
        internal fun toWords(value: PolyGlueData, exchange: PolyGlueExchange): LongArray = if (exchange.implementation) value.transfer() else value.borrow()

        private fun owning(create: (LongArray) -> Int): PolyGlueData = PolyGlueData(PolyGlueHandle.acquire(::nativeRelease, create))

        @JvmStatic
        private external fun nativeAllocate(context: LongArray, size: Long, output: LongArray): Int

        @JvmStatic
        private external fun nativeCopy(context: LongArray, bytes: ByteArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeCopyCount(output: LongArray)

        @JvmStatic
        private external fun nativeSize(owner: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeSlice(owner: LongArray, offset: Long, length: Long, output: LongArray): Int

        @JvmStatic
        private external fun nativeRead(owner: LongArray, output: Array<ByteArray?>): Int

        @JvmStatic
        private external fun nativeWrite(owner: LongArray, offset: Long, bytes: ByteArray): Int

        @JvmStatic
        private external fun nativeRetain(owner: LongArray, output: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(owner: LongArray): Int
    }
}
