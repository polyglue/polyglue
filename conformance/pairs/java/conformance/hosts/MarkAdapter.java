package conformance.hosts;

import conformance.pairs.MarkValue;

/** Converts between the mark of the app and its representation for Java, and rejects a negative weight in both directions. */
public final class MarkAdapter {
    private MarkAdapter() {}

    public static MarkValue toRepresentation(Mark value) {
        return new MarkValue(value.label(), validated(value.weight()));
    }

    public static Mark fromRepresentation(MarkValue value) {
        return new Mark(value.label(), validated(value.weight()));
    }

    private static double validated(double weight) {
        if (weight < 0) {
            throw new IllegalArgumentException("The weight is negative");
        }

        return weight;
    }
}
