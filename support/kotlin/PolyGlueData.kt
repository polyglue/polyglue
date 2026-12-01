package polyglue.support

/**
 * Owns one reference to shared native bytes (section 12).
 *
 * Passing it to a DataRef, DataView or MutableDataView parameter never copies the bytes: native code reads or writes them in place under a scoped lease for the call. A JVM ByteArray lives on a movable heap, so it enters and leaves only through an explicit copy.
 */
public class PolyGlueData internal constructor(private var handle: LongArray?) : AutoCloseable {
    /** The number of bytes. */
    public val size: Long
        get() {
            val output = LongArray(1)
            PolyGlueRuntimeError.check(nativeSize(borrow(), output))
            return output[0]
        }

    /** A reference to a range of the same storage, so the bytes are not copied. */
    public fun slice(offset: Long, length: Long): PolyGlueData {
        val slice = LongArray(4)
        PolyGlueRuntimeError.check(nativeSlice(borrow(), offset, length, slice))
        return PolyGlueData(slice)
    }

    /** An explicit copy of the bytes into an independent ByteArray. */
    public fun toByteArray(): ByteArray {
        val output = arrayOfNulls<ByteArray>(1)
        PolyGlueRuntimeError.check(nativeRead(borrow(), output))
        return output[0] ?: throw PolyGlueRuntimeError(PolyGlueStatus.InternalError)
    }

    override fun close() {
        val released = synchronized(this) {
            val previous = handle
            handle = null
            previous
        }

        if (released != null) {
            PolyGlueRuntimeError.check(nativeRelease(released))
        }
    }

    internal fun borrow(): LongArray = synchronized(this) {
        handle ?: throw PolyGlueRuntimeError(PolyGlueStatus.StaleHandle)
    }

    public companion object {
        /** New zero-filled storage of the given size, owned by the process runtime. */
        @JvmStatic
        public fun allocate(size: Long): PolyGlueData {
            val owner = LongArray(4)
            PolyGlueRuntimeError.check(nativeAllocate(ServiceRegistry.context.token, size, owner))
            return PolyGlueData(owner)
        }

        /** An explicit snapshot of the bytes. The runtime counts it as one copy. */
        @JvmStatic
        public fun copyOf(bytes: ByteArray): PolyGlueData {
            val owner = LongArray(4)
            PolyGlueRuntimeError.check(nativeCopy(ServiceRegistry.context.token, bytes, owner))
            return PolyGlueData(owner)
        }

        /** The copies the runtime has made since the process started, and their total size in bytes, in that order. */
        @JvmStatic
        public fun copyCount(): LongArray {
            val output = LongArray(2)
            nativeCopyCount(output)
            return output
        }

        // Adopts an owner token that native code transferred, such as a DataRef result.
        internal fun adopt(words: LongArray, offset: Int): PolyGlueData = PolyGlueData(words.copyOfRange(offset, offset + 4))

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
        private external fun nativeRelease(owner: LongArray): Int
    }
}
