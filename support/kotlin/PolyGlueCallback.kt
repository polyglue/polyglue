package polyglue.support

internal fun interface PolyGlueCallback {
    fun invoke(operation: Int, input: LongArray, inputBytes: Array<ByteArray?>?, output: LongArray, outputBytes: Array<ByteArray?>?, completion: LongArray?, execution: LongArray?, failure: Array<ByteArray?>): Int
}
