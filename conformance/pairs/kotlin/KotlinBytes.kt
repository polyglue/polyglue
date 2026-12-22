package conformance.pairs.kotlin

import polyglue.support.PolyGlueData

/** Bytes that count up from the first one, and their sum. */
internal object KotlinBytes {
    fun range(first: Int, size: Int): ByteArray = ByteArray(size) { (first + it).toByte() }

    fun create(first: Int, size: Int): PolyGlueData {
        val data = PolyGlueData.allocate(size.toLong())
        data.write(range(first, size))
        return data
    }

    fun are(data: PolyGlueData, first: Int, size: Int): Boolean = data.toByteArray().contentEquals(range(first, size))

    fun sum(data: PolyGlueData): UInt = data.toByteArray().sumOf { it.toUByte().toUInt() }
}
