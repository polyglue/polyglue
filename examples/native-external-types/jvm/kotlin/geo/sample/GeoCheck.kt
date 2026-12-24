package geo.sample

import app.maps.Distance
import app.maps.GeoPoint
import app.maps.Marker
import geo.Found
import geo.Leg
import geo.kotlin.LocationService
import geo.kotlin.MarkerBoard
import geo.kotlin.RouteGuide
import geo.kotlin.TripPlanner
import geo.SpanGeoPoint
import geo.Stop
import java.util.concurrent.atomic.AtomicInteger
import kotlinx.coroutines.flow.toList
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

// The app's types cross in lists, in a generic record, through a callback and in a stream.
private suspend fun checkRoutes(home: GeoPoint, office: GeoPoint) {
    val guide = RouteGuide.create()
    val ends = guide.ends(listOf(home, GeoPoint(-23.0, -46.5), office))
    expect(ends == SpanGeoPoint(home, office), "the ends of a route")
    expect(guide.reversed(ends) == SpanGeoPoint(office, home), "the ends the other way round")
    expect(guide.legs(Distance(900.0), 200.0) == listOf(Distance(700.0), Distance(200.0)), "a distance split into legs")
    expect(guide.total(listOf(Distance(300.0), Distance(150.0))) == Distance(450.0), "the total of a list of distances")
    expect(guide.walk(home) { point, walked -> GeoPoint(point.latitude, point.longitude + walked.meters / 100.0) } == GeoPoint(-23.5, -43.5), "a walk the Kotlin callback moved east")
    expectConversionFailure("a generic record that leaves the map") { guide.reversed(SpanGeoPoint(home, GeoPoint(-95.0, 0.0))) }
    expectConversionFailure("a list result with a negative distance") { guide.legs(Distance(900.0), 1000.0) }
    expectConversionFailure("a negative distance in a list") { guide.total(listOf(Distance(300.0), Distance(-1.0))) }
    expectConversionFailure("a callback result outside the map") { guide.walk(home) { point, _ -> GeoPoint(point.latitude, 200.0) } }

    expect(guide.trail(home, 20).toList() == List(20) { step -> GeoPoint(-22.5 + step, -46.5) }, "the points of a stream")
    expectConversionFailure("a stream that leaves the map") { runBlocking { guide.trail(GeoPoint(88.0, 0.0), 5).toList() } }
}

// A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
private suspend fun checkMarkers(home: GeoPoint) {
    val board = MarkerBoard.create()
    val taps = AtomicInteger()
    val flag = Marker("Flag") { taps.incrementAndGet() }
    val placed = board.place(flag)
    expect(placed.title == "Flag" && placed.tap() == 1 && taps.get() == 1, "a tap through C++ reaches the Kotlin marker")

    val tower = board.place(board.landmark("Tower"))
    expect(tower.title == "Tower" && tower.tap() == 1, "a tap of a C++ marker")
    expect(board.tapAll(listOf(flag, tower)) == 4, "a list of markers of both sides")
    expect(board.find("Tower")?.tap() == 3 && board.find("Bridge") == null, "a found marker")

    val pin = board.pin(flag, home)
    expect(pin.marker().title == "Flag" && pin.point() == home, "a pinned marker")
    expect(board.unpin(pin).tap() == 3, "a marker taken from its pin")
    expect(board.last().title == "Tower", "the last marker from an async call")
    expect(board.tour().toList().map { marker -> marker.title } == listOf("Flag", "Tower"), "the markers of a stream")
    expect(board.pickWith(LastMarkerPicker()).tap() == 4, "the marker the Kotlin picker chose")
    val dressed = board.dress { marker -> Marker("Big ${marker.title}") { marker.tap() } }
    expect(dressed.title == "Big Tower" && dressed.tap() == 5, "the marker a Kotlin callback dressed")
    expect(board.order(LastMarkerPicker(), "Bridge").tap() == 1, "a marker the Kotlin picker made")

    expectConversionFailure("an argument without a title") { board.place(Marker("") { 0 }) }
    expectConversionFailure("a result without a title") { board.landmark("") }
    expectConversionFailure("a list element without a title") { board.tapAll(listOf(flag, Marker("") { 0 })) }
    expectConversionFailure("a picker result without a title") { runBlocking { board.order(LastMarkerPicker(), "") } }
    board.clear()
    expect(taps.get() == 3, "a refused call taps nothing")
}

// Kotlin calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a Kotlin tracker the same way.
private suspend fun checkLocations() {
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
    checkRoutes(GeoPoint(-23.5, -46.5), GeoPoint(-22.5, -46.5))
    checkMarkers(home)
    println("Kotlin external types passed")
}

// The Java check runs after the Kotlin coroutine ended, because a coroutine keeps its variables until it does, and it closes the JVM both share.
fun main() {
    runBlocking { checkLocations() }

    JavaGeoCheck.run()
    println("Java external types passed")
}
