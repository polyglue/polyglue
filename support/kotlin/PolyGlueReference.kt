package polyglue.support

// Every generated proxy holds its provider reference through this interface, so a proxy passed as one of its base interfaces lends its own reference instead of becoming a new provider.
internal interface PolyGlueReference {
    val owner: PolyGlueProvider
}
