package polyglue.support;

import java.util.Arrays;
import java.util.function.ToIntFunction;

/**
 * Owns one reference to shared native bytes (section 12).
 *
 * <p>Passing it to a DataRef, DataView or MutableDataView parameter never copies the bytes: native code reads or writes them in place under a scoped lease for the call. A JVM byte array lives on a movable heap, so it enters and leaves only through an explicit copy.
 *
 * <p>The collector releases the reference once nothing refers to it, and release() releases it at once.
 */
public final class PolyGlueData {
    private final PolyGlueHandle storedHandle;

    private PolyGlueData(PolyGlueHandle handle) {
        storedHandle = handle;
    }

    /** New zero-filled storage of the given size, owned by the process runtime. */
    public static PolyGlueData allocate(long size) {
        return owning(owner -> nativeAllocate(ServiceRegistry.context().token(), size, owner));
    }

    /** An explicit snapshot of the bytes. The runtime counts it as one copy. */
    public static PolyGlueData copyOf(byte[] bytes) {
        Values.require(bytes);
        return owning(owner -> nativeCopy(ServiceRegistry.context().token(), bytes, owner));
    }

    /** The copies the runtime has made since the process started, and their total size in bytes, in that order. */
    public static long[] copyCount() {
        PolyGlueBinary.load();
        long[] output = new long[2];
        nativeCopyCount(output);
        return output;
    }

    /** The number of bytes. */
    public long size() {
        long[] output = new long[1];
        PolyGlueRuntimeError.check(nativeSize(borrow(), output));
        return output[0];
    }

    /** A reference to a range of the same storage, so the bytes are not copied. */
    public PolyGlueData slice(long offset, long length) {
        long[] borrowed = borrow();
        return owning(slice -> nativeSlice(borrowed, offset, length, slice));
    }

    /** An explicit copy of the bytes into an independent byte array. */
    public byte[] toByteArray() {
        byte[][] output = new byte[1][];
        PolyGlueRuntimeError.check(nativeRead(borrow(), output));

        if (output[0] == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InternalError);
        }

        return output[0];
    }

    /** Releases this reference at once. A second call does nothing, and a later use fails with a stale handle. The storage lives on while a slice or native code still refers to it. */
    public void release() {
        storedHandle.release();
    }

    /** The words of the reference, which a call lends to native code. */
    public long[] borrow() {
        return storedHandle.borrow();
    }

    /** Adopts an owner token that native code transferred, such as a DataRef result. */
    public static PolyGlueData adopt(long[] words, int offset) {
        return new PolyGlueData(new PolyGlueHandle(Arrays.copyOfRange(words, offset, offset + 4), PolyGlueData::nativeRelease));
    }

    private static PolyGlueData owning(ToIntFunction<long[]> create) {
        return new PolyGlueData(PolyGlueHandle.acquire(PolyGlueData::nativeRelease, create));
    }

    private static native int nativeAllocate(long[] context, long size, long[] output);

    private static native int nativeCopy(long[] context, byte[] bytes, long[] output);

    private static native void nativeCopyCount(long[] output);

    private static native int nativeSize(long[] owner, long[] output);

    private static native int nativeSlice(long[] owner, long offset, long length, long[] output);

    private static native int nativeRead(long[] owner, byte[][] output);

    private static native int nativeRelease(long[] owner);
}
