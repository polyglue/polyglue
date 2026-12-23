package geo.sample;

import app.maps.Distance;
import app.maps.GeoPoint;
import geo.Found;
import geo.Leg;
import geo.LocationService;
import geo.Stop;
import geo.Trip;
import geo.TripPlanner;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Future;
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

        // The JVM closes only when native code holds none of its objects, so neither the odometers nor the couriers of a refused call stay behind.
        ServiceRegistry.close(10_000L);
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
