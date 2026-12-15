package polyglue.support

/** An implementation of an interface that inherits another. Each derived interface binds it as itself by default, and the most derived one wins, so the implementation keeps its derived operations when it crosses as a base interface of any module. Generated code calls it. */
public interface PolyGlueInherited {
    public fun polyglueProvide(binding: PolyGlueBinding)
}
