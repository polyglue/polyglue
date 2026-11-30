package polyglue.support

/** Maps each interface to the implementation registered for it, so one layer finds a service another layer provides. */
public class ServiceRegistry private constructor(private var handle: LongArray?, private val scoped: Boolean) : AutoCloseable {
    /** Closes a registry made with [create], which ends its lookups and registrations, and releases this reference. The global registry ignores it. */
    override fun close() {
        if (this === global) {
            return
        }

        val released = synchronized(this) {
            val previous = handle
            handle = null
            previous
        } ?: return

        if (scoped) {
            PolyGlueRuntimeError.check(nativeClose(released))
        }

        PolyGlueRuntimeError.check(nativeRelease(released))
    }

    internal fun reference(): PolyGlueContextReference {
        val token = LongArray(4)
        PolyGlueRuntimeError.check(nativeReference(borrow(), token))
        return PolyGlueContextReference(token)
    }

    internal fun registerProvider(policy: RegistrationPolicy, bind: (PolyGlueContext) -> PolyGlueProvider, publish: (LongArray?, LongArray, Int, LongArray) -> Int): ServiceRegistration {
        val registration = LongArray(4)

        reference().use { scope ->
            bind(scope.context).use { owner ->
                PolyGlueRuntimeError.check(publish(borrow(), owner.borrow(), policy.native, registration))
            }
        }

        return ServiceRegistration(registration)
    }

    internal fun lookUpProvider(mode: LookupMode, publish: (LongArray?, Int, LongArray) -> Int): PolyGlueProvider {
        return PolyGlueProvider.acquire { owner -> publish(borrow(), mode.native, owner) }
    }

    internal fun containsProvider(query: (LongArray?, IntArray) -> Int): Boolean {
        val present = IntArray(1)
        PolyGlueRuntimeError.check(query(borrow(), present))
        return present[0] != 0
    }

    private fun borrow(): LongArray? {
        if (this === global) {
            return null
        }

        return synchronized(this) {
            handle ?: throw PolyGlueRuntimeError(4)
        }
    }

    public companion object {
        /** The default registry of the context the application selected as its default. */
        public val global: ServiceRegistry = ServiceRegistry(null, false)

        /** The default registry of a context. */
        public fun of(context: PolyGlueContext): ServiceRegistry {
            val handle = LongArray(4)
            PolyGlueRuntimeError.check(nativeDefault(context.token, handle))
            return ServiceRegistry(handle, false)
        }

        /** A new registry in a context, independent of its default registry. */
        public fun create(context: PolyGlueContext): ServiceRegistry {
            val handle = LongArray(4)
            PolyGlueRuntimeError.check(nativeCreate(context.token, handle))
            return ServiceRegistry(handle, true)
        }

        @JvmStatic
        private external fun nativeDefault(context: LongArray, handle: LongArray): Int

        @JvmStatic
        private external fun nativeCreate(context: LongArray, handle: LongArray): Int

        @JvmStatic
        private external fun nativeClose(handle: LongArray): Int

        @JvmStatic
        private external fun nativeRelease(handle: LongArray): Int

        @JvmStatic
        private external fun nativeReference(handle: LongArray?, output: LongArray): Int
    }
}
