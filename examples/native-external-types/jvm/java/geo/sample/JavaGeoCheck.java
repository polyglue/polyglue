package geo.sample;

import app.maps.GeoPoint;
import geo.Found;
import geo.LocationService;
import geo.Stop;
import java.util.List;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

// Java calls the C++ location service with the app's own GeoPoint and implements a tracker that C++ calls, each side converting through its adapter.
public final class JavaGeoCheck {
    private JavaGeoCheck() {}

    public static void run() throws Exception {
        LocationService service = LocationService.create();
        GeoPoint start = service.move(new GeoPoint(-23.5, -46.6), 0.0);
        check(start.equals(new GeoPoint(-23.5, -46.6)), "the moved point");
        check(service.last().get().equals(start), "the last point from an async call");
        check(service.stop("Office").equals(new Stop("Office", start)), "a stop holding the current point");
        check(service.visit(new Stop("Beach", new GeoPoint(-10.0, 1.0))).equals(new Found.Place(new GeoPoint(-10.0, 1.0))), "a stop in the south is a place");
        check(service.visit(new Stop("Harbor", new GeoPoint(10.0, 1.0))) == Found.Nothing.INSTANCE, "a stop in the north finds nothing");
        check(new GeoPoint(-12.0, 2.0).equals(service.nearest(List.of(new GeoPoint(12.0, 1.0), new GeoPoint(-12.0, 2.0)))), "the first southern point of a list");
        check(service.follow(point -> new GeoPoint(point.getLatitude() - 1.0, point.getLongitude()), new GeoPoint(-5.0, 10.0)).equals(new GeoPoint(-6.0, 10.0)), "a point the Java tracker moved south");

        // The Java adapter rejects an argument outside the map before the call, and a tracker that leaves the map fails the call.
        checkConversionFailure(() -> service.move(new GeoPoint(-95.0, 0.0), 1.0), "an argument outside the map");
        checkConversionFailure(() -> service.follow(point -> new GeoPoint(-95.0, 0.0), new GeoPoint(0.0, 0.0)), "a tracker result outside the map");
    }

    private static void checkConversionFailure(Runnable call, String what) {
        try {
            call.run();
        } catch (PolyGlueRuntimeError error) {
            check(error.getStatus() == PolyGlueStatus.ConversionFailed, what);
            return;
        }

        throw new IllegalStateException("The check failed: " + what + " did not fail");
    }

    private static void check(boolean condition, String what) {
        if (!condition) {
            throw new IllegalStateException("The check failed: " + what);
        }
    }
}
