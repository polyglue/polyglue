package polyglue.support

public class PolyGlueRuntimeError(public val status: PolyGlueStatus) : RuntimeException("PolyGlue status $status (${status.code})") {
    init {
        require(status != PolyGlueStatus.Ok)
    }

    internal companion object {
        fun check(code: Int) {
            if (code != 0) {
                throw PolyGlueRuntimeError(PolyGlueStatus.of(code))
            }
        }
    }
}
