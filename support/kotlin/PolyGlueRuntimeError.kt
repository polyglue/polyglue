package polyglue.support

public class PolyGlueRuntimeError(public val status: Int) : RuntimeException("PolyGlue status: ${status.toUInt()}") {
    init {
        require(status != 0)
    }

    internal companion object {
        fun check(status: Int) {
            if (status != 0) {
                throw PolyGlueRuntimeError(status)
            }
        }
    }
}
