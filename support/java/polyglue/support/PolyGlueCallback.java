package polyglue.support;

/** The entry native code calls on a Java provider. Generated code implements it for every interface Java implements. */
@FunctionalInterface
public interface PolyGlueCallback {
    int invoke(int operation, long[] input, byte[][] inputBytes, long[] output, byte[][] outputBytes, long[] completion, long[] execution, byte[][] failure);
}
