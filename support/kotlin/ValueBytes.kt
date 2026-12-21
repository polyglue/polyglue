package polyglue.support.kotlin

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.CharacterCodingException
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

internal const val MaxValueBytes = 64 * 1024 * 1024

internal fun encodeText(value: String, invalid: Int, limit: Int = MaxValueBytes): ByteArray {
    checkTextSize(value, invalid, limit)

    try {
        return value.encodeToByteArray(throwOnInvalidSequence = true)
    } catch (_: CharacterCodingException) {
        throw PolyGlueRuntimeError(PolyGlueStatus.of(invalid))
    }
}

private fun checkTextSize(value: String, invalid: Int, limit: Int) {
    var offset = 0
    var byteCount = 0

    while (offset < value.length) {
        val unit = value[offset++]
        byteCount += when {
            unit.code < 0x80 -> 1
            unit.code < 0x800 -> 2
            unit.isHighSurrogate() && offset < value.length && value[offset].isLowSurrogate() -> {
                offset++
                4
            }
            unit.isSurrogate() -> throw PolyGlueRuntimeError(PolyGlueStatus.of(invalid))
            else -> 3
        }

        if (byteCount > limit) {
            throw PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted)
        }
    }
}

internal fun decodeText(value: ByteArray?): String {
    val bytes = decodeBytes(value)
    return decodeTextRange(bytes, 0, bytes.size)
}

internal fun decodeTextRange(value: ByteArray, start: Int, end: Int): String {
    try {
        return value.decodeToString(start, end, throwOnInvalidSequence = true)
    } catch (_: CharacterCodingException) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
    }
}

internal fun decodeBytes(value: ByteArray?): ByteArray {
    return value ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
}

internal fun allocateScalarArray(count: Int, width: Int): ByteBuffer {
    if (count > MaxValueBytes / width) {
        throw PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted)
    }

    return ByteBuffer.allocate(count * width).order(ByteOrder.nativeOrder())
}

internal fun decodeScalarArray(bytes: ByteArray?, width: Int): ByteBuffer {
    val value = decodeBytes(bytes)

    if (value.size % width != 0) {
        throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
    }

    if (value.size > MaxValueBytes) {
        throw PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted)
    }

    return ByteBuffer.wrap(value).order(ByteOrder.nativeOrder())
}
