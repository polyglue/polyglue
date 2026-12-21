package polyglue.support;

/** The operation, phase and safe message that explain a failed call across languages. */
public record PolyGlueErrorDetails(String operation, String phase, String message) {}
