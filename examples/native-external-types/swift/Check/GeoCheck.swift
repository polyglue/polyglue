import Geo
import Maps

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
        print("Swift external types passed")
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
