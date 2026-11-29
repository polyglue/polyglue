package polyglue.support

import java.util.Collections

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
            is List<*> -> Collections.unmodifiableList(ArrayList(value)) as T
            else -> value
        }

        fun equalPayload(first: Any?, second: Any?): Boolean = if (first is ByteArray && second is ByteArray) first.contentEquals(second) else first == second

        fun payloadHash(value: Any?): Int = if (value is ByteArray) value.contentHashCode() else value.hashCode()
    }
}
