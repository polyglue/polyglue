package polyglue.support.kotlin

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Collections
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

private const val WordBytes = 8
private const val MaxListElements = MaxValueBytes / 16

internal fun encodeTextList(values: List<String>, invalid: Int): ByteArray {
    return encodeList(values, invalid) { value, limit -> encodeText(value, invalid, limit) }
}

internal fun encodeByteList(values: List<ByteArray>, invalid: Int): ByteArray {
    return encodeList(values, invalid) { value, limit ->
        if (value.size > limit) throw PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted)
        value
    }
}

private inline fun <T> encodeList(values: List<T>, invalid: Int, encode: (T, Int) -> ByteArray): ByteArray {
    val count = values.size
    if (count < 0) throw PolyGlueRuntimeError(PolyGlueStatus.of(invalid))
    if (count > MaxListElements) throw PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted)

    val payloadStart = (count + 1) * WordBytes
    var size = payloadStart
    val items = ArrayList<ByteArray>(count)

    for (value in values) {
        if (items.size == count) throw PolyGlueRuntimeError(PolyGlueStatus.of(invalid))
        val bytes = encode(value, MaxValueBytes - size)
        items.add(bytes)
        size += bytes.size
    }

    if (items.size != count) throw PolyGlueRuntimeError(PolyGlueStatus.of(invalid))

    val packed = ByteArray(size)
    val table = ByteBuffer.wrap(packed).order(ByteOrder.LITTLE_ENDIAN)
    table.putLong(count.toLong())
    var start = payloadStart

    for (item in items) {
        item.copyInto(packed, start)
        start += item.size
        table.putLong((start - payloadStart).toLong())
    }

    return packed
}

internal fun decodeTextList(value: ByteArray?): List<String> = decodeList(value, ::decodeTextRange)

internal fun decodeByteList(value: ByteArray?): List<ByteArray> = decodeList(value) { bytes, start, end -> bytes.copyOfRange(start, end) }

private inline fun <T> decodeList(value: ByteArray?, decode: (ByteArray, Int, Int) -> T): List<T> {
    val packed = decodeBytes(value)
    if (packed.size < WordBytes || packed.size > MaxValueBytes) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)

    val table = ByteBuffer.wrap(packed).order(ByteOrder.LITTLE_ENDIAN)
    val count = table.getLong()
    if (count < 0 || count > MaxListElements) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)

    val payloadStart = (count.toInt() + 1) * WordBytes
    if (payloadStart > packed.size) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)

    val size = packed.size - payloadStart
    var start = 0
    val items = List(count.toInt()) {
        val end = table.getLong()
        if (end < start || end > size) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
        val item = decode(packed, payloadStart + start, payloadStart + end.toInt())
        start = end.toInt()
        item
    }

    if (start != size) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
    return Collections.unmodifiableList(items)
}

internal fun <T> copyListValues(values: List<T>): List<T> {
    @Suppress("UNCHECKED_CAST")
    return Collections.unmodifiableList(values.map { if (it is ByteArray) it.copyOf() as T else it })
}

internal fun sameListValues(first: List<*>?, second: List<*>?): Boolean {
    if (first == null || second == null) return first == second
    if (first.size != second.size) return false

    val right = second.iterator()

    for (item in first) {
        val other = right.next()
        val equal = if (item is ByteArray && other is ByteArray) item.contentEquals(other) else item == other
        if (!equal) return false
    }

    return true
}

internal fun listValuesHash(values: List<*>?): Int {
    return values?.fold(1) { hash, item -> 31 * hash + if (item is ByteArray) item.contentHashCode() else item.hashCode() } ?: 0
}
