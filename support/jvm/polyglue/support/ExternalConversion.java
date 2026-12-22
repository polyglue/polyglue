package polyglue.support;

import java.util.function.Supplier;

/** Runs one direction of a user adapter for an external type. Generated code calls it, so a caller never sees a default value or the adapter's own exception type. */
public final class ExternalConversion {
    private ExternalConversion() {}

    /** A PolyGlue failure keeps its status, an exhausted heap stays a resource failure, and any other exception the adapter throws becomes a conversion failure with the adapter's message. */
    public static <T> T run(Supplier<T> conversion) {
        try {
            return conversion.get();
        } catch (PolyGlueRuntimeError error) {
            throw error;
        } catch (OutOfMemoryError error) {
            throw new PolyGlueRuntimeError(PolyGlueStatus.ResourceExhausted);
        } catch (RuntimeException error) {
            final String message = error.getMessage() != null ? error.getMessage() : error.getClass().getName();
            throw new PolyGlueRuntimeError(PolyGlueStatus.ConversionFailed, new PolyGlueErrorDetails("", "conversion", message));
        }
    }
}
