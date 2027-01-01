package polyglue.support.kotlin

import polyglue.support.ValueEquality

/** The value of an operation, or the typed error the IDL declares for it. */
public sealed class PolyGlueResult<out Value, out Error> {
    public data class Success<out Value>(val value: Value) : PolyGlueResult<Value, Nothing>() {
        override fun equals(other: Any?): Boolean = other is Success<*> && ValueEquality.same(value, other.value)
        override fun hashCode(): Int = ValueEquality.hash(value)
    }

    public data class Failure<out Error>(val error: Error) : PolyGlueResult<Nothing, Error>() {
        override fun equals(other: Any?): Boolean = other is Failure<*> && ValueEquality.same(error, other.error)
        override fun hashCode(): Int = ValueEquality.hash(error)
    }
}
