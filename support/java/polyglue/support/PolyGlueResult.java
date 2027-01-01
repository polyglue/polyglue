package polyglue.support;

/**
 * The value of an operation, or the typed error the IDL declares for it.
 *
 * @param <V> the value, which is null for an operation that returns nothing
 * @param <E> the error
 */
public sealed interface PolyGlueResult<V, E> {
    static <V, E> PolyGlueResult<V, E> success(V value) {
        return new Success<>(value);
    }

    static <V, E> PolyGlueResult<V, E> failure(E error) {
        return new Failure<>(error);
    }

    record Success<V, E>(V value) implements PolyGlueResult<V, E> {
        @Override
        public boolean equals(Object other) {
            return other instanceof Success<?, ?> that && ValueEquality.same(value, that.value);
        }

        @Override
        public int hashCode() {
            return ValueEquality.hash(value);
        }
    }

    record Failure<V, E>(E error) implements PolyGlueResult<V, E> {
        @Override
        public boolean equals(Object other) {
            return other instanceof Failure<?, ?> that && ValueEquality.same(error, that.error);
        }

        @Override
        public int hashCode() {
            return ValueEquality.hash(error);
        }
    }
}
