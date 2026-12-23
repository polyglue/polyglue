package polyglue.support.kotlin

public sealed class PolyGlueResult<out Value, out Error> {
    public class Success<out Value>(value: Value) : PolyGlueResult<Value, Nothing>() {
        private val payload = ValueSnapshot.copy(value)
        public val value: Value get() = ValueSnapshot.copy(payload)

        override fun equals(other: Any?): Boolean = other is Success<*> && ValueSnapshot.same(payload, other.payload)
        override fun hashCode(): Int = ValueSnapshot.hash(payload)
    }

    public class Failure<out Error>(error: Error) : PolyGlueResult<Nothing, Error>() {
        private val payload = ValueSnapshot.copy(error)
        public val error: Error get() = ValueSnapshot.copy(payload)

        override fun equals(other: Any?): Boolean = other is Failure<*> && ValueSnapshot.same(payload, other.payload)
        override fun hashCode(): Int = 31 + ValueSnapshot.hash(payload)
    }
}
