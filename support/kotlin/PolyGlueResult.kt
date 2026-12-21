package polyglue.support.kotlin

public sealed class PolyGlueResult<out Value, out Error> {
    public class Success<out Value>(value: Value) : PolyGlueResult<Value, Nothing>() {
        private val payload = snapshot(value)
        public val value: Value get() = snapshot(payload)

        override fun equals(other: Any?): Boolean = other is Success<*> && equalPayload(payload, other.payload)
        override fun hashCode(): Int = payloadHash(payload)
    }

    public class Failure<out Error>(error: Error) : PolyGlueResult<Nothing, Error>() {
        private val payload = snapshot(error)
        public val error: Error get() = snapshot(payload)

        override fun equals(other: Any?): Boolean = other is Failure<*> && equalPayload(payload, other.payload)
        override fun hashCode(): Int = 31 + payloadHash(payload)
    }

    private companion object {
        @Suppress("UNCHECKED_CAST")
        fun <T> snapshot(value: T): T = when (value) {
            is ByteArray -> value.copyOf() as T
            is List<*> -> copyListValues(value) as T
            else -> value
        }

        fun equalPayload(first: Any?, second: Any?): Boolean = when {
            first is ByteArray && second is ByteArray -> first.contentEquals(second)
            first is List<*> && second is List<*> -> sameListValues(first, second)
            else -> first == second
        }

        fun payloadHash(value: Any?): Int = when (value) {
            is ByteArray -> value.contentHashCode()
            is List<*> -> listValuesHash(value)
            else -> value.hashCode()
        }
    }
}
