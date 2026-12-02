package polyglue.support

/**
 * Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
 *
 * The generated code adds `set`, `get`, `clear`, `contains`, `notify` and `observe` for each interface.
 */
public object ServiceRegistry {
    /** The process runtime is created by the first call that needs it and is never closed. Every first native call reaches it or a slot here, so the app binary is open before native code runs. */
    internal val context: PolyGlueContext
        get() {
            PolyGlueBinary.load()
            val token = LongArray(4)
            PolyGlueRuntimeError.check(nativeContext(token))
            return PolyGlueContext(token)
        }

    internal fun setProvider(bind: (PolyGlueContext) -> PolyGlueProvider, publish: (LongArray) -> Int) {
        val owner = bind(context)

        try {
            PolyGlueRuntimeError.check(publish(owner.borrow()))
        } finally {
            owner.release()
        }
    }

    internal fun lookUp(publish: (LongArray) -> Int): PolyGlueProvider {
        PolyGlueBinary.load()
        return PolyGlueProvider.acquire(publish)
    }

    internal fun query(read: (IntArray) -> Int): Boolean {
        PolyGlueBinary.load()
        val present = IntArray(1)
        PolyGlueRuntimeError.check(read(present))
        return present[0] != 0
    }

    /** Releases the Kotlin implementations whose last native reference was dropped on a thread without a JVM. Call it from a JVM thread. */
    public fun drainDeferredReleases() {
        PolyGlueBinary.load()
        PolyGlueRuntimeError.check(nativeDrain())
    }

    @JvmStatic
    private external fun nativeContext(output: LongArray): Int

    @JvmStatic
    private external fun nativeDrain(): Int
}
