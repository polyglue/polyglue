package polyglue.support;

import java.util.Arrays;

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
    public long getSize() {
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

    /** Copies the bytes into the storage. Bytes past the end fail with an invalid argument, and bytes another owner also holds are read-only and fail with an invalid state. */
    public void write(byte[] bytes) {
        write(bytes, 0);
    }

    /** Copies the bytes into the storage at an offset. Bytes past the end fail with an invalid argument, and bytes another owner also holds are read-only and fail with an invalid state. */
    public void write(byte[] bytes, long offset) {
        PolyGlueRuntimeError.check(nativeWrite(borrow(), offset, bytes));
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

    /** A new owner token for a native caller, which owns it from then on, so this reference stays usable. */
    public long[] transfer() {
        long[] output = new long[4];
        PolyGlueRuntimeError.check(nativeRetain(borrow(), output));
        return output;
    }

    /** Borrows a view native code lent a Java implementation. The view ends when the call returns, so a later use fails with a stale handle. */
    public static PolyGlueData borrowed(long[] words, int offset) {
        return new PolyGlueData(new PolyGlueHandle(Arrays.copyOfRange(words, offset, offset + 4), null));
    }

    /** Retains a DataRef native code lent a Java implementation, so the implementation may keep it after its call. */
    public static PolyGlueData retained(long[] words, int offset) {
        long[] lent = Arrays.copyOfRange(words, offset, offset + 4);
        return owning(owner -> nativeRetain(lent, owner));
    }

    /** Inside a value, a Java implementation retains the bytes its caller lent, and a caller adopts the bytes a native call returned. */
    public static PolyGlueData fromWords(long[] words, int offset, PolyGlueExchange exchange) {
        if (exchange.isImplementation()) {
            return retained(words, offset);
        }

        PolyGlueData adopted = adopt(words, offset);
        exchange.claim(words, offset);
        return adopted;
    }

    /** Inside a value, a caller lends its bytes for the call, and a Java implementation transfers a new owner that native code releases. */
    public static long[] toWords(PolyGlueData value, PolyGlueExchange exchange) {
        if (!exchange.isImplementation()) {
            return value.borrow();
        }

        long[] owner = value.transfer();
        exchange.track(owner, PolyGlueData::releaseToken);
        return owner;
    }

    static int releaseToken(long[] owner) {
        return nativeRelease(owner);
    }

    private static PolyGlueData owning(NativeCall create) {
        return new PolyGlueData(PolyGlueHandle.acquire(PolyGlueData::nativeRelease, create));
    }

    private static native int nativeAllocate(long[] context, long size, long[] output);

    private static native int nativeCopy(long[] context, byte[] bytes, long[] output);

    private static native void nativeCopyCount(long[] output);

    private static native int nativeSize(long[] owner, long[] output);

    private static native int nativeSlice(long[] owner, long offset, long length, long[] output);

    private static native int nativeRead(long[] owner, byte[][] output);

    private static native int nativeWrite(long[] owner, long offset, byte[] bytes);

    private static native int nativeRetain(long[] owner, long[] output);

    private static native int nativeRelease(long[] owner);
}
