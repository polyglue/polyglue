package polyglue.support;

/** The business result of an operation: a Success with its value or a Failure with its typed error. A success without a value holds null. */
public abstract sealed class PolyGlueResult<V, E> {
    private PolyGlueResult() {}

    public static <V, E> PolyGlueResult<V, E> success(V value) {
        return new Success<>(value);
    }

    public static <V, E> PolyGlueResult<V, E> failure(E error) {
        return new Failure<>(error);
    }

    /** A successful result. It keeps its own copy of an array or container value. */
    public static final class Success<V, E> extends PolyGlueResult<V, E> {
        private final V storedValue;

        public Success(V value) {
            storedValue = ValueLists.copy(value);
        }

        public V value() {
            return ValueLists.copy(storedValue);
        }

        @Override
        public boolean equals(Object other) {
            return other instanceof Success<?, ?> that && ValueLists.same(storedValue, that.storedValue);
        }

        @Override
        public int hashCode() {
            return ValueLists.hash(storedValue);
        }

        @Override
        public String toString() {
            return "Success(" + storedValue + ")";
        }
    }

    /** A failed result with the typed error the operation declares. */
    public static final class Failure<V, E> extends PolyGlueResult<V, E> {
        private final E storedError;

        public Failure(E error) {
            storedError = ValueLists.copy(java.util.Objects.requireNonNull(error, "error"));
        }

        public E error() {
            return ValueLists.copy(storedError);
        }

        @Override
        public boolean equals(Object other) {
            return other instanceof Failure<?, ?> that && ValueLists.same(storedError, that.storedError);
        }

        @Override
        public int hashCode() {
            return 31 + ValueLists.hash(storedError);
        }

        @Override
        public String toString() {
            return "Failure(" + storedError + ")";
        }
    }
}
