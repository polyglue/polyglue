package polyglue.support;

/** An async call of native code that a caller waits for. */
public final class NativeCall extends NativeObject {
    private NativeCall(long address) {
        super(address);
    }

    public native void watch(AsyncOutcome outcome);

    public native void cancel();
}
