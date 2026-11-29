package polyglue.support

public class PolyGlueContext private constructor(internal val token: LongArray) {
    public companion object {
        public fun borrowingNative(token: LongArray): PolyGlueContext {
            require(token.size == 4)
            return PolyGlueContext(token.copyOf())
        }
    }
}
