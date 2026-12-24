package geo.sample;

import app.maps.Distance;
import app.maps.GeoPoint;
import app.maps.Marker;
import geo.Found;
import geo.Leg;
import geo.LocationService;
import geo.MarkerBoard;
import geo.Pin;
import geo.RouteGuide;
import geo.SpanGeoPoint;
import geo.Stop;
import geo.Trip;
import geo.TripPlanner;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;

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

        // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
        Leg leg = service.leg(new Distance(1000.0), new Distance(250.0));
        check(leg.equals(new Leg(new Distance(1000.0), new Distance(250.0))), "a leg holding two distances");
        check(service.leg(new Distance(1000.0), null).detour() == null, "a leg with no detour");
        check(service.remaining(leg, new Distance(400.0)).equals(new Distance(850.0)), "the distance left");
        check(service.measure(walked -> new Distance(walked.getMeters() + 100.0), new Distance(50.0)).equals(new Distance(150.0)), "a distance the Java odometer added");
        check(service.walked().equals(new Distance(150.0)), "the distance walked");
        checkConversionFailure(() -> service.remaining(leg, new Distance(-1.0)), "a negative argument");
        checkConversionFailure(() -> service.measure(walked -> new Distance(-1.0), new Distance(50.0)), "a negative odometer result");

        // The adapter refuses the length of a trip after C++ handed over its odometers, which the failed call releases at once.
        Trip planned = TripPlanner.plan(1000.0).get(0);
        check(planned.odometer().add(planned.length()).equals(new Distance(1000.0)), "a planned trip");
        int odometers = TripPlanner.odometers();
        checkConversionFailure(() -> TripPlanner.plan(50_000_000.0), "a planned trip longer than the equator");
        ExecutionException refused = failure(TripPlanner.start(50_000_000.0));
        check(refused.getCause() instanceof PolyGlueRuntimeError error && error.getStatus() == PolyGlueStatus.ConversionFailed, "a started trip longer than the equator");
        check(TripPlanner.odometers() <= odometers, "a refused trip leaves no odometer behind");

        // The adapter refuses the length before the courier runs, and C++ reads which operation failed and why.
        check(TripPlanner.send(CompletableFuture::completedFuture, 1000.0).isEmpty(), "a delivered parcel");
        check(TripPlanner.send(CompletableFuture::completedFuture, 50_000_000.0).equals("geo.Courier.deliver|conversion|The distance is longer than the equator"), "the details of a delivery longer than the equator");

        checkRoutes(new GeoPoint(-23.5, -46.5), new GeoPoint(-22.5, -46.5));
        checkMarkers(new GeoPoint(-23.5, -46.5));

        // The JVM closes only when native code holds none of its objects, so neither the odometers, the couriers nor the markers of a refused call stay behind.
        closeJvm();
    }

    // A marker that came back from C++ holds a native reference to itself until the collector frees it, so each attempt collects first.
    private static void closeJvm() {
        for (int attempt = 0; attempt < 100; attempt++) {
            System.gc();

            try {
                ServiceRegistry.close(100L);
                return;
            } catch (PolyGlueRuntimeError error) {
                check(error.getStatus() == PolyGlueStatus.DrainPending, "the JVM waits for the objects native code holds");
            }
        }

        throw new IllegalStateException("The check failed: native code still holds a Java or Kotlin object");
    }

    // The app's types cross in lists, in a generic record, through a callback and in a stream.
    private static void checkRoutes(GeoPoint home, GeoPoint office) throws Exception {
        RouteGuide guide = RouteGuide.create();
        SpanGeoPoint ends = guide.ends(List.of(home, new GeoPoint(-23.0, -46.5), office));
        check(ends.equals(new SpanGeoPoint(home, office)), "the ends of a route");
        check(guide.reversed(ends).equals(new SpanGeoPoint(office, home)), "the ends the other way round");
        check(guide.legs(new Distance(900.0), 200.0).equals(List.of(new Distance(700.0), new Distance(200.0))), "a distance split into legs");
        check(guide.total(List.of(new Distance(300.0), new Distance(150.0))).equals(new Distance(450.0)), "the total of a list of distances");
        check(guide.walk(home, (point, walked) -> new GeoPoint(point.getLatitude(), point.getLongitude() + walked.getMeters() / 100.0)).equals(new GeoPoint(-23.5, -43.5)), "a walk the Java callback moved east");
        checkConversionFailure(() -> guide.reversed(new SpanGeoPoint(home, new GeoPoint(-95.0, 0.0))), "a generic record that leaves the map");
        checkConversionFailure(() -> guide.legs(new Distance(900.0), 1000.0), "a list result with a negative distance");
        checkConversionFailure(() -> guide.total(List.of(new Distance(300.0), new Distance(-1.0))), "a negative distance in a list");
        checkConversionFailure(() -> guide.walk(home, (point, walked) -> new GeoPoint(point.getLatitude(), 200.0)), "a callback result outside the map");

        List<GeoPoint> points = StreamCollector.collect(guide.trail(home, 20)).get(10, TimeUnit.SECONDS);
        check(points.size() == 20 && points.get(19).equals(new GeoPoint(-3.5, -46.5)), "the points of a stream");
        ExecutionException ended = failure(StreamCollector.collect(guide.trail(new GeoPoint(88.0, 0.0), 5)));
        check(ended.getCause() instanceof PolyGlueRuntimeError error && error.getStatus() == PolyGlueStatus.ConversionFailed, "a stream that leaves the map");
    }

    // A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
    private static void checkMarkers(GeoPoint home) throws Exception {
        MarkerBoard board = MarkerBoard.create();
        AtomicInteger taps = new AtomicInteger();
        Marker flag = new Marker("Flag", taps::incrementAndGet);
        Marker placed = board.place(flag);
        check(placed.getTitle().equals("Flag") && placed.tap() == 1 && taps.get() == 1, "a tap through C++ reaches the Java marker");

        Marker tower = board.place(board.landmark("Tower"));
        check(tower.getTitle().equals("Tower") && tower.tap() == 1, "a tap of a C++ marker");
        check(board.tapAll(List.of(flag, tower)) == 4, "a list of markers of both sides");
        check(board.find("Tower").tap() == 3 && board.find("Bridge") == null, "a found marker");

        Pin pin = board.pin(flag, home);
        check(pin.marker().getTitle().equals("Flag") && pin.point().equals(home), "a pinned marker");
        check(board.unpin(pin).tap() == 3, "a marker taken from its pin");
        check(board.last().get(10, TimeUnit.SECONDS).getTitle().equals("Tower"), "the last marker from an async call");
        List<Marker> toured = StreamCollector.collect(board.tour()).get(10, TimeUnit.SECONDS);
        check(toured.stream().map(Marker::getTitle).toList().equals(List.of("Flag", "Tower")), "the markers of a stream");
        check(board.pickWith(new JavaMarkerPicker()).tap() == 4, "the marker the Java picker chose");
        Marker dressed = board.dress(marker -> new Marker("Big " + marker.getTitle(), marker::tap));
        check(dressed.getTitle().equals("Big Tower") && dressed.tap() == 5, "the marker a Java callback dressed");
        check(board.order(new JavaMarkerPicker(), "Bridge").get(10, TimeUnit.SECONDS).tap() == 1, "a marker the Java picker made");

        checkConversionFailure(() -> board.place(new Marker("", () -> 0)), "an argument without a title");
        checkConversionFailure(() -> board.landmark(""), "a result without a title");
        checkConversionFailure(() -> board.tapAll(List.of(flag, new Marker("", () -> 0))), "a list element without a title");
        check(failure(board.order(new JavaMarkerPicker(), "")).getCause() instanceof PolyGlueRuntimeError error && error.getStatus() == PolyGlueStatus.ConversionFailed, "a picker result without a title");
        board.clear();
        check(taps.get() == 3, "a refused call taps nothing");
    }

    private static ExecutionException failure(Future<?> pending) throws InterruptedException {
        try {
            pending.get();
        } catch (ExecutionException error) {
            return error;
        }

        throw new IllegalStateException("The check failed: the pending call did not fail");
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
