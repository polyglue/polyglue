package conformance.pairs.kotlin

/** The partner that Kotlin implements. */
internal class KotlinPartner : Partner {
    override fun nextBool(value: Boolean): Boolean = KotlinCases.follow(KotlinCases.booleans, value)

    override fun nextInt8(value: Byte): Byte = KotlinCases.follow(KotlinCases.int8, value)

    override fun nextInt16(value: Short): Short = KotlinCases.follow(KotlinCases.int16, value)

    override fun nextInt32(value: Int): Int = KotlinCases.follow(KotlinCases.int32, value)

    override fun nextInt64(value: Long): Long = KotlinCases.follow(KotlinCases.int64, value)

    override fun nextUint8(value: UByte): UByte = KotlinCases.follow(KotlinCases.uint8, value)

    override fun nextUint16(value: UShort): UShort = KotlinCases.follow(KotlinCases.uint16, value)

    override fun nextUint32(value: UInt): UInt = KotlinCases.follow(KotlinCases.uint32, value)

    override fun nextUint64(value: ULong): ULong = KotlinCases.follow(KotlinCases.uint64, value)

    override fun nextFloat32(value: Float): Float = KotlinCases.follow(KotlinCases.float32, value)

    override fun nextFloat64(value: Double): Double = KotlinCases.follow(KotlinCases.float64, value)

    override fun nextText(value: String): String = KotlinCases.follow(KotlinCases.texts, value)

    override fun nextBytes(value: ByteArray): ByteArray = KotlinCases.follow(KotlinCases.bytes, value)

    override fun echoBool(value: Boolean): Boolean = value

    override fun echoInt8(value: Byte): Byte = value

    override fun echoInt16(value: Short): Short = value

    override fun echoInt32(value: Int): Int = value

    override fun echoInt64(value: Long): Long = value

    override fun echoUint8(value: UByte): UByte = value

    override fun echoUint16(value: UShort): UShort = value

    override fun echoUint32(value: UInt): UInt = value

    override fun echoUint64(value: ULong): ULong = value

    override fun echoFloat32(value: Float): Float = value

    override fun echoFloat64(value: Double): Double = value

    override fun echoText(value: String): String = value

    override fun echoBytes(value: ByteArray): ByteArray = value

    override fun malformedText(): String = KotlinCases.MALFORMED_TEXT
}
