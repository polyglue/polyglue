package polyglue.support;

/** One native call that writes its result into the given words and returns its status. Generated code passes it as a lambda. */
public interface NativeCall {
    int call(long[] words);
}
