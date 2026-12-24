package polyglue.support;

import java.lang.reflect.Constructor;
import java.lang.reflect.InvocationTargetException;
import java.util.concurrent.ConcurrentHashMap;

/**
 * Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
 *
 * <p>The slot of an interface is reached through its class, as in {@code ServiceRegistry.get(Store.class)}.
 */
public final class ServiceRegistry {
    /** Binds an implementation as a provider in the attachment of the JVM. */
    public interface Bind {
        PolyGlueProvider bind(PolyGlueContext context);
    }

    /** Reads whether a slot holds an implementation into the first element of the output. */
    public interface Query {
        int query(int[] present);
    }

    private static final ConcurrentHashMap<Class<?>, ServiceBinding<?>> BINDINGS = new ConcurrentHashMap<>();

    private ServiceRegistry() {}

    /** Sets the implementation every layer reaches through the interface, replacing the previous one. */
    public static <T> void set(Class<T> type, T implementation) {
        binding(type).set(type.cast(implementation));
    }

    /** Gets the interface. The service reaches the current implementation at every call, so it can be obtained before any layer sets it. The collector releases it, and release() releases it at once. */
    public static <T> T get(Class<T> type) {
        return binding(type).get();
    }

    public static void clear(Class<?> type) {
        binding(type).clear();
    }

    public static boolean contains(Class<?> type) {
        return binding(type).contains();
    }

    /** Tells every observer of the interface that its data changed. Observers read the new values through its methods. */
    public static void notify(Class<?> type) {
        PolyGlueRuntimeError.check(binding(type).notifyObservers());
    }

    /** Runs the listener once at once and then after every set, clear and notify of the interface, until the returned observation is closed. */
    public static ServiceChanges observe(Class<?> type, Runnable listener) {
        ServiceBinding<?> slot = binding(type);
        return ServiceChanges.open(listener, slot::observe);
    }

    /** Releases the Java implementations whose last native reference was dropped on a thread without a JVM. Call it from a JVM thread. */
    public static void drainDeferredReleases() {
        PolyGlueBinary.load();
        PolyGlueRuntimeError.check(nativeDrain());
    }

    /** The process runtime is created by the first call that needs it and is never closed. */
    public static PolyGlueContext context() {
        PolyGlueBinary.load();
        long[] token = new long[4];
        PolyGlueRuntimeError.check(nativeContext(token));
        return new PolyGlueContext(token);
    }

    /** The attachment of the JVM in the process runtime, shared by Kotlin and Java. The first use opens it. Generated code binds every implementation in it, and it holds every reference that Kotlin and Java keep. */
    public static PolyGlueContext host() {
        PolyGlueBinary.load();
        long[] token = new long[4];
        PolyGlueRuntimeError.check(nativeHost(token));
        return new PolyGlueContext(token);
    }

    /**
     * Detaches Kotlin and Java from the process runtime: clears the services they set, ends their observations and waits until native code has released every Kotlin and Java object it holds. Services that other languages set keep working, and the references Kotlin and Java still hold fail with ClosedAttachment.
     *
     * <p>It fails with DrainPending when native code still holds an object after the time limit. The JVM then stays closing, and another call goes on waiting. After a successful close, the next use attaches the JVM again.
     */
    public static void close(long timeoutMillis) {
        drainDeferredReleases();
        PolyGlueRuntimeError.check(nativeClose(timeoutMillis));
    }

    public static void setProvider(Bind bind, NativeCall publish) {
        PolyGlueProvider owner = bind.bind(host());

        try {
            PolyGlueRuntimeError.check(publish.call(owner.borrow()));
        } finally {
            owner.release();
        }
    }

    public static PolyGlueProvider lookUp(NativeCall publish) {
        PolyGlueBinary.load();
        return PolyGlueProvider.keep(publish);
    }

    public static boolean query(Query read) {
        PolyGlueBinary.load();
        int[] present = new int[1];
        PolyGlueRuntimeError.check(read.query(present));
        return present[0] != 0;
    }

    // Every slot operation starts here, so the app binary is open before the first one reaches native code.
    @SuppressWarnings("unchecked")
    private static <T> ServiceBinding<T> binding(Class<T> type) {
        PolyGlueBinary.load();
        ServiceBinding<?> known = BINDINGS.get(type);

        if (known != null) {
            return (ServiceBinding<T>) known;
        }

        ServiceBinding<?> created = create(type);
        ServiceBinding<?> raced = BINDINGS.putIfAbsent(type, created);
        return (ServiceBinding<T>) (raced != null ? raced : created);
    }

    // A generated interface names its binding, which lives in the interface's own package and has a private constructor.
    private static ServiceBinding<?> create(Class<?> type) {
        PolyGlueService service = type.getAnnotation(PolyGlueService.class);

        if (service == null) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.InvalidArgument);
        }

        try {
            Constructor<? extends ServiceBinding<?>> constructor = service.value().getDeclaredConstructor();
            constructor.setAccessible(true);
            return constructor.newInstance();
        } catch (NoSuchMethodException | InstantiationException | IllegalAccessException | InvocationTargetException error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.IncompatibleContract);
        }
    }

    private static native int nativeContext(long[] output);

    private static native int nativeHost(long[] output);

    private static native int nativeClose(long timeoutMillis);

    private static native int nativeDrain();
}
