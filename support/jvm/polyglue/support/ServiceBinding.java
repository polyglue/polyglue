package polyglue.support;

/** The service slot of one interface. Generated code implements it, and ServiceRegistry finds it through the PolyGlueService annotation of the interface. */
public interface ServiceBinding<T> {
    void set(T implementation);

    T get();

    void clear();

    boolean contains();

    int notifyObservers();

    int observe(Object observer, long[] observation);
}
