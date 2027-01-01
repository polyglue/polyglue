package conformance.hosts;

/** Converts between the distance of the app and its meters for Java, and rejects a negative distance in both directions. */
public final class DistanceAdapter {
    private DistanceAdapter() {}

    public static double toRepresentation(Distance value) {
        return validated(value.meters());
    }

    public static Distance fromRepresentation(double value) {
        return new Distance(validated(value));
    }

    private static double validated(double meters) {
        if (meters < 0) {
            throw new IllegalArgumentException("The distance is negative");
        }

        return meters;
    }
}
