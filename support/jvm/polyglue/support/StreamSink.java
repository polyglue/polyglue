package polyglue.support;

/** The writing end of a native stream that a Kotlin or Java implementation fills. */
public final class StreamSink extends NativeObject {
    private StreamSink(long address) {
        super(address);
    }

    /** Whether the stream took the item. It takes one only while its reader waits for more, and it throws Cancelled after the reader left. */
    public boolean offer(Object item) {
        PolyGlueStatus status = PolyGlueStatus.of(nativeOffer(item));

        if (status != PolyGlueStatus.Ok && status != PolyGlueStatus.NotReady) {
            throw new PolyGlueRuntimeError(status);
        }

        return status == PolyGlueStatus.Ok;
    }

    /** Runs the action once, from any thread, when the stream has room again or its reader left. */
    public native void watch(Runnable ready);

    /** Runs the action once, from any thread, when the reader cancels the stream or drops it unread. */
    public native void onCancel(Runnable stop);

    /** Ends the stream after its last item. */
    public void end() {
        finish(PolyGlueStatus.Ok);
    }

    /** Ends the stream with a failure that its reader receives. */
    public void fail(Throwable failure) {
        nativeFail(failure);
        releaseNative();
    }

    /** Ends the stream without another item. */
    public void cancel() {
        finish(PolyGlueStatus.Cancelled);
    }

    private void finish(PolyGlueStatus status) {
        nativeEnd(status.getCode());
        releaseNative();
    }

    private native int nativeOffer(Object item);

    private native void nativeEnd(int status);

    private native void nativeFail(Throwable failure);
}
