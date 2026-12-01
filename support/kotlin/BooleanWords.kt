package polyglue.support

internal fun decodeBoolean(word: Long): Boolean = when (word) {
    0L -> false
    1L -> true
    else -> throw PolyGlueRuntimeError(PolyGlueStatus.InvalidDescriptor)
}
