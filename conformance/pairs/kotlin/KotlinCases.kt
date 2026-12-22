package conformance.pairs.kotlin

/** The case values of Kotlin, written apart from those of every other host. */
internal object KotlinCases {
    val booleans = listOf("scalars.bool.false" to false, "scalars.bool.true" to true)
    val int8 = integers("int8", Byte.MIN_VALUE, Byte.MAX_VALUE, 0)
    val int16 = integers("int16", Short.MIN_VALUE, Short.MAX_VALUE, 0)
    val int32 = integers("int32", Int.MIN_VALUE, Int.MAX_VALUE, 0)
    val int64 = integers("int64", Long.MIN_VALUE, Long.MAX_VALUE, 0L)
    val uint8 = integers("uint8", UByte.MIN_VALUE, UByte.MAX_VALUE, 0u.toUByte())
    val uint16 = integers("uint16", UShort.MIN_VALUE, UShort.MAX_VALUE, 0u.toUShort())
    val uint32 = integers("uint32", UInt.MIN_VALUE, UInt.MAX_VALUE, 0u)
    val uint64 = integers("uint64", ULong.MIN_VALUE, ULong.MAX_VALUE, 0uL)
    val float32 = floats("float32", -0.0f, Float.NaN, Float.POSITIVE_INFINITY, Float.MIN_VALUE, Float.MAX_VALUE)
    val float64 = floats("float64", -0.0, Double.NaN, Double.POSITIVE_INFINITY, Double.MIN_VALUE, Double.MAX_VALUE)

    // The accent of the word is a separate code point, so a host that normalizes text fails.
    val texts = listOf("strings.string.empty" to "", "strings.string.unicode" to "Ac\u0327a\u0303o \u6771\u4EAC \uD83C\uDF89", "strings.string.embedded-nul" to "a\u0000b")
    val bytes = listOf("strings.bytes.empty" to byteArrayOf(), "strings.bytes.embedded-nul" to byteArrayOf(0, 1, 0, -1), "strings.bytes.large" to ByteArray(1 shl 20) { index -> (index * 31L % 251).toByte() })

    // A surrogate without its pair has no UTF-8 form.
    const val MALFORMED_TEXT = "a\uD800b"

    /** The value after a known one. The first match counts, because the minimum of an unsigned type is zero. */
    fun <T : Any> follow(table: List<Pair<String, T>>, value: T): T {
        val index = table.indexOfFirst { (_, known) -> same(known, value) }
        require(index >= 0) { "Kotlin received a value that is not a case" }
        return table[(index + 1) % table.size].second
    }

    /** Boxed floats are equal when their bits are equal, and every NaN is equal. */
    fun same(left: Any, right: Any): Boolean = if (left is ByteArray && right is ByteArray) left.contentEquals(right) else left == right

    private fun <T : Any> integers(type: String, minimum: T, maximum: T, zero: T): List<Pair<String, T>> = listOf("scalars.$type.minimum" to minimum, "scalars.$type.maximum" to maximum, "scalars.$type.zero" to zero)

    private fun <T : Any> floats(type: String, negativeZero: T, nan: T, infinity: T, subnormal: T, maximum: T): List<Pair<String, T>> {
        val prefix = "scalars.$type"
        return listOf("$prefix.negative-zero" to negativeZero, "$prefix.nan" to nan, "$prefix.infinity" to infinity, "$prefix.subnormal" to subnormal, "$prefix.maximum" to maximum)
    }
}
