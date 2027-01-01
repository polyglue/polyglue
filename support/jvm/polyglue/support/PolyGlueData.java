package polyglue.support;

/**
 * Owns one reference to shared native bytes.
 *
 * <p>Passing it to a DataRef, DataView or MutableDataView parameter never copies the bytes. A JVM byte array lives on a movable heap, so it enters and leaves only through an explicit copy.
 */
public final class PolyGlueData extends NativeObject {
    private PolyGlueData(long address) {
        super(address);
    }

    /** New zero-filled storage of the given size. */
    public static native PolyGlueData allocate(long size);

    /** An explicit copy of the bytes. */
    public static native PolyGlueData copyOf(byte[] bytes);

    /** The copies the runtime has made since the process started, and their total size in bytes, in that order. */
    public static long[] copyCount() {
        long[] output = new long[2];
        nativeCopyCount(output);
        return output;
    }

    /** The number of bytes. */
    public native long getSize();

    /** A reference to a range of the same storage, so the bytes are not copied. */
    public native PolyGlueData slice(long offset, long length);

    /** An explicit copy of the bytes into an independent byte array. */
    public native byte[] toByteArray();

    /** Copies the bytes into the storage. Bytes past the end fail with InvalidArgument, and storage that another owner also holds is read-only and fails with InvalidState. */
    public void write(byte[] bytes) {
        write(bytes, 0);
    }

    /** Copies the bytes into the storage at an offset. */
    public native void write(byte[] bytes, long offset);

    /** Releases this reference at once. The storage lives on while a slice or native code still refers to it. */
    public void release() {
        releaseNative();
    }

    private static native void nativeCopyCount(long[] output);
}
