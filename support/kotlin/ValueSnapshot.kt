@file:OptIn(ExperimentalUnsignedTypes::class)

package polyglue.support.kotlin

import java.util.Collections

// The copy, equality and hash of the values a record, a variant case or a result holds. Lists, sets and maps are copied into unmodifiable ones and every array inside them is copied and compared by content, at any depth. Other values are immutable and stay shared.
internal object ValueSnapshot {
    @Suppress("UNCHECKED_CAST")
    fun <T> copy(value: T): T = when (value) {
        is List<*> -> Collections.unmodifiableList(value.map { copy(it) })
        is Set<*> -> Collections.unmodifiableSet(LinkedHashSet(value))
        is Map<*, *> -> Collections.unmodifiableMap(value.mapValuesTo(LinkedHashMap()) { copy(it.value) })
        is ByteArray -> value.copyOf()
        is ShortArray -> value.copyOf()
        is IntArray -> value.copyOf()
        is LongArray -> value.copyOf()
        is UByteArray -> value.copyOf()
        is UShortArray -> value.copyOf()
        is UIntArray -> value.copyOf()
        is ULongArray -> value.copyOf()
        is FloatArray -> value.copyOf()
        is DoubleArray -> value.copyOf()
        is BooleanArray -> value.copyOf()
        else -> value
    } as T

    fun same(first: Any?, second: Any?): Boolean = when {
        first is List<*> && second is List<*> -> first.size == second.size && first.zip(second).all { (left, right) -> same(left, right) }
        first is Map<*, *> && second is Map<*, *> -> first.size == second.size && first.all { (key, value) -> second.containsKey(key) && same(value, second[key]) }
        first is ByteArray && second is ByteArray -> first.contentEquals(second)
        first is ShortArray && second is ShortArray -> first.contentEquals(second)
        first is IntArray && second is IntArray -> first.contentEquals(second)
        first is LongArray && second is LongArray -> first.contentEquals(second)
        first is UByteArray && second is UByteArray -> first.contentEquals(second)
        first is UShortArray && second is UShortArray -> first.contentEquals(second)
        first is UIntArray && second is UIntArray -> first.contentEquals(second)
        first is ULongArray && second is ULongArray -> first.contentEquals(second)
        first is FloatArray && second is FloatArray -> first.contentEquals(second)
        first is DoubleArray && second is DoubleArray -> first.contentEquals(second)
        first is BooleanArray && second is BooleanArray -> first.contentEquals(second)
        else -> first == second
    }

    fun hash(value: Any?): Int = when (value) {
        is List<*> -> value.fold(1) { result, item -> 31 * result + hash(item) }
        is Map<*, *> -> value.entries.sumOf { (key, item) -> key.hashCode() xor hash(item) }
        is ByteArray -> value.contentHashCode()
        is ShortArray -> value.contentHashCode()
        is IntArray -> value.contentHashCode()
        is LongArray -> value.contentHashCode()
        is UByteArray -> value.contentHashCode()
        is UShortArray -> value.contentHashCode()
        is UIntArray -> value.contentHashCode()
        is ULongArray -> value.contentHashCode()
        is FloatArray -> value.contentHashCode()
        is DoubleArray -> value.contentHashCode()
        is BooleanArray -> value.contentHashCode()
        else -> value.hashCode()
    }
}
