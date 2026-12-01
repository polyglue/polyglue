package polyglue.support

import java.io.ByteArrayOutputStream

// Packs a list of records, references or other owned elements into one byte array for the native side. It holds the element count, then each element's words and the bytes of each of its byte slots, every number as a little-endian 64-bit word and an absent slot as -1.
internal class RecordListWriter(count: Int, private val slots: IntArray) {
    private val output = ByteArrayOutputStream()

    init {
        word(count.toLong())
    }

    fun element(words: LongArray, bytes: Array<ByteArray?>?, failure: Int) {
        words.forEach { word(it) }

        for (slot in slots) {
            val value = bytes?.get(slot)

            if (value == null) {
                word(-1L)
                continue
            }

            word(value.size.toLong())
            output.write(value)
        }

        if (output.size() > MaxValueBytes) throw PolyGlueRuntimeError(PolyGlueStatus.of(failure))
    }

    fun toByteArray(): ByteArray = output.toByteArray()

    private fun word(value: Long) {
        for (index in 0 until 8) {
            output.write((value ushr (index * 8)).toInt() and 0xff)
        }
    }
}
