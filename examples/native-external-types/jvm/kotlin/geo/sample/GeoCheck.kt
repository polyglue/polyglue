package geo.sample

import app.maps.Distance
import app.maps.GeoPoint
import geo.Found
import geo.Leg
import geo.kotlin.LocationService
import geo.kotlin.TripPlanner
import geo.Stop
import kotlinx.coroutines.runBlocking
import polyglue.support.PolyGlueRuntimeError
import polyglue.support.PolyGlueStatus

private fun expect(condition: Boolean, what: String) {
    check(condition) { "The check failed: $what" }
}

private fun expectConversionFailure(what: String, call: () -> Unit) {
    try {
        call()
    } catch (error: PolyGlueRuntimeError) {
        expect(error.status == PolyGlueStatus.ConversionFailed, what)
        return
    }

    error("The check failed: $what did not fail")
}

// Kotlin calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a Kotlin tracker the same way. The Java check runs after it with the models both share.
fun main() = runBlocking {
    val service = LocationService.create()
    val home = GeoPoint(-23.5, -46.6)
    expect(service.current() == home, "the current point")
    expect(service.move(home, 111000.0) == GeoPoint(-22.5, -46.6), "a point moved one degree north")
    expect(service.last() == GeoPoint(-22.5, -46.6), "the last point from an async call")

    expect(service.stop("Office") == Stop("Office", GeoPoint(-22.5, -46.6)), "a stop holding the current point")
    expect(service.visit(Stop("Beach", GeoPoint(-10.0, 1.0))) == Found.Place(GeoPoint(-10.0, 1.0)), "a stop in the south is a place")
    expect(service.visit(Stop("Harbor", GeoPoint(10.0, 1.0))) == Found.Nothing.INSTANCE, "a stop in the north finds nothing")
    expect(service.nearest(listOf(GeoPoint(12.0, 1.0), GeoPoint(-12.0, 2.0))) == GeoPoint(-12.0, 2.0), "the first southern point of a list")
    expect(service.nearest(listOf(GeoPoint(12.0, 1.0))) == null, "no southern point")

    // C++ calls the Kotlin tracker, which receives and returns the app's GeoPoint.
    expect(service.follow(EastTracker(1.5), GeoPoint(-5.0, 10.0)) == GeoPoint(-5.0, 11.5), "a point the Kotlin tracker moved east")

    // The Kotlin adapter rejects a point outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
    expectConversionFailure("an argument outside the map") { service.move(GeoPoint(-95.0, 0.0), 1.0) }
    expectConversionFailure("a result outside the map") { service.move(GeoPoint(89.5, 0.0), 222000.0) }
    expectConversionFailure("a tracker result outside the map") { service.follow(EastTracker(200.0), GeoPoint(0.0, 0.0)) }
    expectConversionFailure("a list element outside the map") { service.nearest(listOf(GeoPoint(-12.0, 2.0), GeoPoint(0.0, 190.0))) }

    // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
    val leg = service.leg(Distance(1000.0), Distance(250.0))
    expect(leg == Leg(Distance(1000.0), Distance(250.0)), "a leg holding two distances")
    expect(service.leg(Distance(1000.0), null).detour() == null, "a leg with no detour")
    expect(service.remaining(leg, Distance(400.0)) == Distance(850.0), "the distance left")
    expect(service.measure(TripOdometer(100.0), Distance(50.0)) == Distance(150.0), "a distance the Kotlin odometer added")
    expect(service.walked() == Distance(150.0), "the distance walked")
    expectConversionFailure("a negative argument") { service.remaining(leg, Distance(-1.0)) }
    expectConversionFailure("a negative result") { service.remaining(leg, Distance(2000.0)) }
    expectConversionFailure("a negative odometer result") { service.measure(TripOdometer(-100.0), Distance(50.0)) }

    // The Kotlin adapter refuses the length of a trip after C++ handed over its odometers, which the failed call releases at once.
    expect(TripPlanner.plan(1000.0).map { trip -> trip.odometer().add(trip.length()) } == listOf(Distance(1000.0), Distance(1000.0)), "two planned trips")
    expect(TripPlanner.start(1000.0).length() == Distance(1000.0), "a started trip")
    val odometers = TripPlanner.odometers()
    expectConversionFailure("a planned trip longer than the equator") { TripPlanner.plan(50_000_000.0) }
    expectConversionFailure("a started trip longer than the equator") { runBlocking { TripPlanner.start(50_000_000.0) } }
    expect(TripPlanner.odometers() <= odometers, "a refused trip leaves no odometer behind")

    // The adapter refuses the length before the courier runs, and C++ reads which operation failed and why.
    expect(TripPlanner.send(KotlinCourier(), 1000.0).isEmpty(), "a delivered parcel")
    expect(TripPlanner.send(KotlinCourier(), 50_000_000.0) == "geo.Courier.deliver|conversion|The distance is longer than the equator", "the details of a delivery longer than the equator")
    println("Kotlin external types passed")

    JavaGeoCheck.run()
    println("Java external types passed")
}
