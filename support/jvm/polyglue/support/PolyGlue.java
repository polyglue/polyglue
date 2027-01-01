package polyglue.support;

/** What an app can do with every object that PolyGlue gives it. */
public final class PolyGlue {
    private PolyGlue() {}

    /**
     * Releases a native object at once instead of when the collector frees it. Call it only to free something heavy, such as a camera, a file or a connection, right away.
     *
     * <p>A second call does nothing, and a later use of the object fails with StaleHandle. An object that Kotlin or Java implements has nothing to release.
     */
    public static void release(Object object) {
        if (object instanceof NativeObject) {
            ((NativeObject) object).releaseNative();
        }
    }
}
