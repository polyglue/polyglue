package polyglue.support;

import java.lang.reflect.Constructor;
import java.lang.reflect.InvocationTargetException;
import java.util.concurrent.ConcurrentHashMap;
import java.util.function.Function;
import java.util.function.ToIntFunction;

/**
 * Every interface has one service slot in the process runtime. Any layer can set it, the last implementation set wins and every caller reaches it.
 *
 * <p>The slot of an interface is reached through its class, as in {@code ServiceRegistry.get(Store.class)}.
 */
public final class ServiceRegistry {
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

    public static void setProvider(Function<PolyGlueContext, PolyGlueProvider> bind, ToIntFunction<long[]> publish) {
        PolyGlueProvider owner = bind.apply(context());

        try {
            PolyGlueRuntimeError.check(publish.applyAsInt(owner.borrow()));
        } finally {
            owner.release();
        }
    }

    public static PolyGlueProvider lookUp(ToIntFunction<long[]> publish) {
        return PolyGlueProvider.acquire(publish);
    }

    public static boolean query(ToIntFunction<int[]> read) {
        int[] present = new int[1];
        PolyGlueRuntimeError.check(read.applyAsInt(present));
        return present[0] != 0;
    }

    // Every slot operation starts here, so the app binary is open before the first one reaches native code.
    @SuppressWarnings("unchecked")
    private static <T> ServiceBinding<T> binding(Class<T> type) {
        PolyGlueBinary.load();
        return (ServiceBinding<T>) BINDINGS.computeIfAbsent(type, ServiceRegistry::create);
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

    private static native int nativeDrain();
}
