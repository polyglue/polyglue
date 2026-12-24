package app.maps;

import geo.MarkerHandle;

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
public final class JavaMarkerAdapter {
    private JavaMarkerAdapter() {}

    public static MarkerHandle toRepresentation(Marker value) {
        validated(value.title());
        return new AppJavaMarkerHandle(value);
    }

    public static Marker fromRepresentation(MarkerHandle value) {
        return new Marker(validated(value.title()), value::tap);
    }

    private static String validated(String title) {
        if (title.isEmpty()) {
            throw new IllegalArgumentException("The marker has no title");
        }

        return title;
    }
}
