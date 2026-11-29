package polyglue.support

internal fun interface PolyGlueCallback {
    fun invoke(operation: Int, input: LongArray, output: LongArray): Int
}
