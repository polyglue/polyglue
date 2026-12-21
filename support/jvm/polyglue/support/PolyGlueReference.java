package polyglue.support;

/** Every generated proxy holds its provider reference through this interface, so a proxy passed back lends its own reference instead of becoming a new provider. */
public interface PolyGlueReference {
    PolyGlueProvider polyglueOwner();
}
