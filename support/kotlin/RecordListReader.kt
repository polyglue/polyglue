package polyglue.support

import java.nio.ByteBuffer
import java.nio.ByteOrder

// Unpacks a list that the native side packed in the layout RecordListWriter writes. A truncated or malformed list fails with InvalidDescriptor.
internal class RecordListReader(value: ByteArray?, private val width: Int, private val slots: IntArray) {
    private val buffer = ByteBuffer.wrap(value ?: throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)).order(ByteOrder.LITTLE_ENDIAN)

    val count: Int

    init {
        val total = word()

        if (total < 0 || total > buffer.remaining() / (width * 8L)) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
        count = total.toInt()
    }

    fun words(): LongArray = LongArray(width) { word() }

    fun bytes(): Array<ByteArray?>? {
        if (slots.isEmpty()) return null

        val result = arrayOfNulls<ByteArray>(width)

        for (slot in slots) {
            val size = word()

            if (size == -1L) continue
            if (size < 0 || size > buffer.remaining()) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)

            val bytes = ByteArray(size.toInt())
            buffer.get(bytes)
            result[slot] = bytes
        }

        return result
    }

    fun finish() {
        if (buffer.hasRemaining()) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
    }

    private fun word(): Long {
        if (buffer.remaining() < 8) throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
        return buffer.getLong()
    }
}
