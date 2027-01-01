package polyglue.support;

/** An object of Kotlin or Java with a native part, which the collector frees with it. */
public abstract class NativeObject {
    private final long storedAddress;

    protected NativeObject(long address) {
        storedAddress = address;
        NativeCleaner.register(this, () -> nativeDestroy(address));
    }

    final void releaseNative() {
        nativeRelease(storedAddress);
    }

    // The native part stays in place during the call, because the call keeps this object reachable.
    private native void nativeRelease(long address);

    private static native void nativeDestroy(long address);
}
