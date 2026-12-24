package app.maps;

import geo.MarkerHandle;

// Lets other languages reach a marker of the app.
public final class AppJavaMarkerHandle implements MarkerHandle {
    private final Marker marker;

    public AppJavaMarkerHandle(Marker marker) {
        this.marker = marker;
    }

    @Override
    public String title() {
        return marker.title();
    }

    @Override
    public int tap() {
        return marker.tap();
    }
}
