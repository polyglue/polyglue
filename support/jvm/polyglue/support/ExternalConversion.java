package polyglue.support;

/**
 * Converts between a type of the app and the type of the IDL that crosses, through the adapter of the app.
 *
 * @param <T> the type of the app
 * @param <R> the type of the IDL
 */
public abstract class ExternalConversion<T, R> {
    private final Class<T> storedType;

    protected ExternalConversion(Class<T> type) {
        storedType = type;
    }

    protected abstract R toRepresentation(T value);

    protected abstract T fromRepresentation(R value);

    /** The name JNI gives to the type of the app. */
    final String descriptor() {
        String name = storedType.getName().replace('.', '/');
        return storedType.isArray() ? name : "L" + name + ";";
    }

    @SuppressWarnings("unchecked")
    final Object write(Object value) {
        try {
            return toRepresentation((T) value);
        } catch (RuntimeException error) {
            throw failure(error);
        }
    }

    @SuppressWarnings("unchecked")
    final Object read(Object value) {
        try {
            return fromRepresentation((R) value);
        } catch (RuntimeException error) {
            throw failure(error);
        }
    }

    // A PolyGlue failure keeps its status, and any other exception of the adapter becomes a conversion failure with its message.
    private static PolyGlueRuntimeError failure(RuntimeException error) {
        if (error instanceof PolyGlueRuntimeError) {
            return (PolyGlueRuntimeError) error;
        }

        String message = error.getMessage() != null ? error.getMessage() : error.getClass().getName();
        return new PolyGlueRuntimeError(PolyGlueStatus.ConversionFailed, new PolyGlueErrorDetails("", "conversion", message));
    }
}
