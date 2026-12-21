package polyglue.support;

/** The business result of an operation: a Success with its value or a Failure with its typed error. A success without a value holds null. */
public sealed interface PolyGlueResult<V, E> permits PolyGlueResult.Success, PolyGlueResult.Failure {
    static <V, E> PolyGlueResult<V, E> success(V value) {
        return new Success<>(value);
    }

    static <V, E> PolyGlueResult<V, E> failure(E error) {
        return new Failure<>(error);
    }

    /** A successful result. It keeps its own copy of an array or container value. */
    record Success<V, E>(V value) implements PolyGlueResult<V, E> {
        public Success {
            value = ValueLists.copy(value);
        }

        @Override
        public V value() {
            return ValueLists.copy(value);
        }

        @Override
        public boolean equals(Object other) {
            return other instanceof Success<?, ?> that && ValueLists.same(value, that.value);
        }

        @Override
        public int hashCode() {
            return ValueLists.hash(value);
        }

        @Override
        public String toString() {
            return "Success(" + value + ")";
        }
    }

    /** A failed result with the typed error the operation declares. */
    record Failure<V, E>(E error) implements PolyGlueResult<V, E> {
        public Failure {
            error = ValueLists.copy(java.util.Objects.requireNonNull(error, "error"));
        }

        @Override
        public E error() {
            return ValueLists.copy(error);
        }

        @Override
        public boolean equals(Object other) {
            return other instanceof Failure<?, ?> that && ValueLists.same(error, that.error);
        }

        @Override
        public int hashCode() {
            return 31 + ValueLists.hash(error);
        }

        @Override
        public String toString() {
            return "Failure(" + error + ")";
        }
    }
}
