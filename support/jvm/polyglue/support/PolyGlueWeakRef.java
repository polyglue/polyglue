package polyglue.support;

/**
 * Names an object without keeping it alive.
 *
 * @param <T> the interface of the object
 */
public final class PolyGlueWeakRef<T> extends NativeObject {
    /** Takes an object that native code gave. An object that Kotlin or Java implements has no native owner, so it fails with InvalidArgument. */
    public PolyGlueWeakRef(T object) {
        this(weaken(object));
    }

    private PolyGlueWeakRef(long address) {
        super(address);
    }

    /** The object while it lives, or null after its last owner has gone. */
    public native T lock();

    /** Releases the weak reference at once. The object is not affected, and a later use of the reference fails with StaleHandle. */
    public void release() {
        releaseNative();
    }

    private static native long weaken(Object object);
}
