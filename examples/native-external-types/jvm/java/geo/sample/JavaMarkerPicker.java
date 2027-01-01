package geo.sample;

import app.maps.Marker;
import geo.MarkerPicker;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.atomic.AtomicInteger;

/** Picks the last marker of the board and makes markers that count their own taps. */
final class JavaMarkerPicker implements MarkerPicker {
    @Override
    public Marker pick(List<Marker> markers) {
        return markers.get(markers.size() - 1);
    }

    @Override
    public CompletableFuture<Marker> create(String title) {
        return CompletableFuture.completedFuture(new Marker(title, new AtomicInteger()::incrementAndGet));
    }
}
