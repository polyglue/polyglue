package app.maps;

public final class DistanceAdapter {
    private DistanceAdapter() {}

    public static double toRepresentation(Distance value) {
        return value.meters();
    }

    public static Distance fromRepresentation(double value) {
        return new Distance(value);
    }
}
