package polyglue.support;

/** Writes a record or a variant as bytes for an android.os.Parcel. */
public final class ParcelBytes {
    private ParcelBytes() {}

    public static native byte[] write(Object value);

    public static <T> T read(Class<T> type, byte[] bytes) {
        return type.cast(nativeRead(type, bytes));
    }

    private static native Object nativeRead(Class<?> type, byte[] bytes);
}
