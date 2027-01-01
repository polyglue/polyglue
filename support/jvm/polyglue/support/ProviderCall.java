package polyglue.support;

/** An async call of native code that a Kotlin or Java implementation answers. */
public final class ProviderCall extends NativeObject {
    private ProviderCall(long address) {
        super(address);
    }

    /** Calls the method of the implementation, which returns its future in Java. Kotlin gives the continuation of the coroutine and gets the result or the marker of a suspended function. */
    public native Object invoke(Object continuation);

    public native void succeed(Object value);

    public native void fail(Throwable failure);

    /** Runs the action once when the caller cancels the call, at once when it already did. */
    public native void onCancel(Runnable stop);
}
