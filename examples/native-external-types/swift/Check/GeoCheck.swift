import Geo
import Maps
import PolyGlue

// Swift calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a Swift tracker the same way.
@main
enum GeoCheck {
    static func main() async throws {
        let service = try LocationService.create()
        let home = GeoPoint(latitude: -23.5, longitude: -46.6)
        let north = GeoPoint(latitude: -22.5, longitude: -46.6)
        try expect(try service.current() == home, "the current point")
        try expect(try service.move(point: home, meters: 111000.0) == north, "a point moved one degree north")
        try expect(try await service.last() == north, "the last point from an async call")

        let office = try service.stop(name: "Office")
        try expect(office.name == "Office" && office.point == north, "a stop holding the current point")
        let beach = GeoPoint(latitude: -10.0, longitude: 1.0)

        guard case .place(let place) = try service.visit(stop: Stop(name: "Beach", point: beach)), place == beach else {
            throw CheckFailure(what: "a stop in the south is a place")
        }

        guard case .nothing = try service.visit(stop: Stop(name: "Harbor", point: GeoPoint(latitude: 10.0, longitude: 1.0))) else {
            throw CheckFailure(what: "a stop in the north finds nothing")
        }

        let south = GeoPoint(latitude: -12.0, longitude: 2.0)
        try expect(try service.nearest(points: [GeoPoint(latitude: 12.0, longitude: 1.0), south]) == south, "the first southern point of a list")
        try expect(try service.nearest(points: [GeoPoint(latitude: 12.0, longitude: 1.0)]) == nil, "no southern point")

        // C++ calls the Swift tracker, which receives and returns the app's GeoPoint.
        let followed = try service.follow(tracker: EastTracker(degrees: 1.5), point: GeoPoint(latitude: -5.0, longitude: 10.0))
        try expect(followed == GeoPoint(latitude: -5.0, longitude: 11.5), "a point the Swift tracker moved east")

        // The Swift adapter rejects a point outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
        try expectConversionFailure("an argument outside the map") { _ = try service.move(point: GeoPoint(latitude: -95.0, longitude: 0.0), meters: 1.0) }
        try expectConversionFailure("a result outside the map") { _ = try service.move(point: GeoPoint(latitude: 89.5, longitude: 0.0), meters: 222000.0) }
        try expectConversionFailure("a tracker result outside the map") { _ = try service.follow(tracker: EastTracker(degrees: 200.0), point: GeoPoint(latitude: 0.0, longitude: 0.0)) }
        try expectConversionFailure("a list element outside the map") { _ = try service.nearest(points: [south, GeoPoint(latitude: 0.0, longitude: 190.0)]) }

        // A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
        let leg = try service.leg(length: Distance(meters: 1000.0), detour: Distance(meters: 250.0))
        try expect(leg.length == Distance(meters: 1000.0) && leg.detour == Distance(meters: 250.0), "a leg holding two distances")
        try expect(try service.leg(length: Distance(meters: 1000.0), detour: nil).detour == nil, "a leg with no detour")
        try expect(try service.remaining(leg: leg, walked: Distance(meters: 400.0)) == Distance(meters: 850.0), "the distance left")
        try expect(try service.measure(odometer: TripOdometer(start: 100.0), walked: Distance(meters: 50.0)) == Distance(meters: 150.0), "a distance the Swift odometer added")
        try expect(try service.walked() == Distance(meters: 150.0), "the distance walked")
        try expectConversionFailure("a negative argument") { _ = try service.remaining(leg: leg, walked: Distance(meters: -1.0)) }
        try expectConversionFailure("a negative result") { _ = try service.remaining(leg: leg, walked: Distance(meters: 2000.0)) }
        try expectConversionFailure("a negative odometer result") { _ = try service.measure(odometer: TripOdometer(start: -100.0), walked: Distance(meters: 50.0)) }
        try await checkRoutes(home: GeoPoint(latitude: -23.5, longitude: -46.5), office: GeoPoint(latitude: -22.5, longitude: -46.5))
        try await checkMarkers(home: GeoPoint(latitude: -23.5, longitude: -46.5))
        print("Swift external types passed")
    }

    // The app's types cross in lists, in a generic record, through a callback and in a stream.
    private static func checkRoutes(home: GeoPoint, office: GeoPoint) async throws {
        let guide = try RouteGuide.create()
        let ends = try guide.ends(route: [home, GeoPoint(latitude: -23.0, longitude: -46.5), office])
        try expect(ends.start == home && ends.end == office, "the ends of a route")
        let reversed = try guide.reversed(ends: ends)
        try expect(reversed.start == office && reversed.end == home, "the ends the other way round")
        try expect(try guide.legs(total: Distance(meters: 900.0), last: 200.0) == [Distance(meters: 700.0), Distance(meters: 200.0)], "a distance split into legs")
        try expect(try guide.total(legs: [Distance(meters: 300.0), Distance(meters: 150.0)]) == Distance(meters: 450.0), "the total of a list of distances")
        let walked = try guide.walk(start: home) { point, walked in GeoPoint(latitude: point.latitude, longitude: point.longitude + walked.meters / 100.0) }
        try expect(walked == GeoPoint(latitude: -23.5, longitude: -43.5), "a walk the Swift callback moved east")
        try expectConversionFailure("a generic record that leaves the map") { _ = try guide.reversed(ends: SpanGeoPoint(start: home, end: GeoPoint(latitude: -95.0, longitude: 0.0))) }
        try expectConversionFailure("a list result with a negative distance") { _ = try guide.legs(total: Distance(meters: 900.0), last: 1000.0) }
        try expectConversionFailure("a negative distance in a list") { _ = try guide.total(legs: [Distance(meters: 300.0), Distance(meters: -1.0)]) }
        try expectConversionFailure("a callback result outside the map") { _ = try guide.walk(start: home) { point, _ in GeoPoint(latitude: point.latitude, longitude: 200.0) } }

        var points: [GeoPoint] = []

        for try await point in try guide.trail(start: home, steps: 20) {
            points.append(point)
        }

        try expect(points.count == 20 && points.last == GeoPoint(latitude: -3.5, longitude: -46.5), "the points of a stream")

        do {
            for try await point in try guide.trail(start: GeoPoint(latitude: 88.0, longitude: 0.0), steps: 5) {
                try expect(point.latitude <= 90.0, "a point on the map")
            }
        } catch let error as PolyGlueRuntimeError {
            try expect(error.status == .conversionFailed, "a stream that leaves the map")
            return
        }

        throw CheckFailure(what: "a stream that leaves the map did not fail")
    }

    // A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
    private static func checkMarkers(home: GeoPoint) async throws {
        let board = try MarkerBoard.create()
        let taps = TapCounter()
        let flag = Marker(title: "Flag") { taps.count() }
        let placed = try board.place(marker: flag)
        try expect(try placed.title == "Flag" && placed.tap() == 1 && taps.total == 1, "a tap through C++ reaches the Swift marker")

        let tower = try board.place(marker: board.landmark(title: "Tower"))
        try expect(try tower.title == "Tower" && tower.tap() == 1, "a tap of a C++ marker")
        try expect(try board.tapAll(markers: [flag, tower]) == 4, "a list of markers of both sides")
        try expect(try board.find(title: "Tower")?.tap() == 3 && board.find(title: "Bridge") == nil, "a found marker")

        let pin = try board.pin(marker: flag, point: home)
        try expect(pin.marker.title == "Flag" && pin.point == home, "a pinned marker")
        try expect(try board.unpin(pin: pin).tap() == 3, "a marker taken from its pin")
        let last = try await board.last()
        try expect(last.title == "Tower", "the last marker from an async call")
        var titles: [Swift.String] = []

        for try await marker in try board.tour() {
            titles.append(marker.title)
        }

        try expect(titles == ["Flag", "Tower"], "the markers of a stream")
        try expect(try board.pickWith(picker: LastMarkerPicker()).tap() == 4, "the marker the Swift picker chose")
        let dressed = try board.dress { marker in Marker(title: "Big \(marker.title)") { try marker.tap() } }
        try expect(try dressed.title == "Big Tower" && dressed.tap() == 5, "the marker a Swift callback dressed")
        let bridge = try await board.order(picker: LastMarkerPicker(), title: "Bridge")
        try expect(try bridge.tap() == 1, "a marker the Swift picker made")

        let untitled = Marker(title: "") { 0 }
        try expectConversionFailure("an argument without a title") { _ = try board.place(marker: untitled) }
        try expectConversionFailure("a result without a title") { _ = try board.landmark(title: "") }
        try expectConversionFailure("a list element without a title") { _ = try board.tapAll(markers: [flag, untitled]) }
        do {
            _ = try await board.order(picker: LastMarkerPicker(), title: "")
            throw CheckFailure(what: "a picker result without a title did not fail")
        } catch let error as PolyGlueRuntimeError {
            try expect(error.status == .conversionFailed, "a picker result without a title")
        }

        try board.clear()
        try expect(taps.total == 3, "a refused call taps nothing")
    }

    private static func expect(_ condition: Swift.Bool, _ what: Swift.String) throws {
        guard condition else {
            throw CheckFailure(what: what)
        }
    }

    private static func expectConversionFailure(_ what: Swift.String, _ call: () throws -> Swift.Void) throws {
        do {
            try call()
        } catch let error as PolyGlueRuntimeError {
            try expect(error.status == .conversionFailed, what)
            return
        }

        throw CheckFailure(what: "\(what) did not fail")
    }
}
