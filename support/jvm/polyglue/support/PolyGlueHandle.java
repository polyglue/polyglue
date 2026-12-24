package polyglue.support;

/** Owns the words of one native token. The collector releases an owning handle once nothing refers to its words, and release() releases it at once. A handle without a release function only borrows a token that native code lends for one call. */
final class PolyGlueHandle {
    /** Releases the native token behind the words. */
    @FunctionalInterface
    interface Release {
        int release(long[] words);
    }

    private final Release storedRelease;
    private long[] storedWords;
    private PolyGlueCleaner.Registration storedRegistration;

    // The cleaner watches the words rather than this object, so a call that receives the words keeps them reachable until it returns.
    PolyGlueHandle(long[] words, Release release) {
        storedWords = words;
        storedRelease = release;

        if (release != null) {
            long[] copy = words.clone();
            storedRegistration = PolyGlueCleaner.register(words, () -> release.release(copy));
        }
    }

    static PolyGlueHandle acquire(Release release, NativeCall create) {
        long[] words = new long[4];
        PolyGlueRuntimeError.check(create.call(words));
        return new PolyGlueHandle(words, release);
    }

    /** Owns a token that stays in the JVM. The attachment of the JVM holds it, and a token it refuses is released. */
    static PolyGlueHandle keep(long[] words, Release release) {
        int status = PolyGlueProvider.hold(words);

        if (status != PolyGlueStatus.Ok.getCode()) {
            release.release(words);
        }

        PolyGlueRuntimeError.check(status);
        return new PolyGlueHandle(words, release);
    }

    synchronized long[] borrow() {
        if (storedWords == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.StaleHandle);
        }

        return storedWords;
    }

    /** Hands the token to native code, which releases it, so this handle no longer owns it. */
    long[] transfer() {
        synchronized (this) {
            long[] words = borrow();
            storedWords = null;

            if (storedRegistration != null) {
                storedRegistration.unregister();
                storedRegistration = null;
            }

            return words;
        }
    }

    /** Releases the token at once. A second call does nothing. */
    void release() {
        long[] released;

        synchronized (this) {
            released = storedWords;
            storedWords = null;

            if (storedRegistration != null) {
                storedRegistration.unregister();
                storedRegistration = null;
            }
        }

        if (released != null && storedRelease != null) {
            PolyGlueRuntimeError.check(storedRelease.release(released));
        }
    }
}
