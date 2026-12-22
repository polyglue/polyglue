import asyncio
from collections.abc import Callable

from east_tracker import EastTracker
from geo.api import Found, FoundNothing, FoundPlace, Leg, LocationService, Stop
from maps.distance import Distance
from maps.geo_point import GeoPoint
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from trip_odometer import TripOdometer


# Python calls the C++ location service with the app's own GeoPoint, which each side converts through its adapter, and lets C++ call a Python tracker the same way.
class GeoCheck:
    @staticmethod
    def expect(actual: object, expected: object, what: str) -> None:
        if type(actual) is not type(expected) or actual != expected:
            raise AssertionError(f"The check failed: {what}: received {actual!r}, expected {expected!r}")

    @staticmethod
    def expect_conversion_failure(action: Callable[[], object], what: str) -> None:
        try:
            action()
        except PolyGlueError as error:
            GeoCheck.expect(error.status, PolyGlueStatus.CONVERSION_FAILED, what)
            return

        raise AssertionError(f"The check failed: {what}")

    async def run(self) -> None:
        service = LocationService.create()
        GeoCheck.expect(service.current(), GeoPoint(-23.5, -46.6), "the current point is the app's GeoPoint")
        GeoCheck.expect(service.move(service.current(), 111000), GeoPoint(-22.5, -46.6), "a point moved one degree north")
        GeoCheck.expect(await service.last(), GeoPoint(-22.5, -46.6), "the last point from an async call")

        office = service.stop("Office")
        GeoCheck.expect(office, Stop(name="Office", point=GeoPoint(-22.5, -46.6)), "a stop holding the current point")
        GeoCheck.expect(hash(office), hash(Stop(name="Office", point=GeoPoint(-22.5, -46.6))), "equal stops have equal hashes")
        place: Found = service.visit(Stop(name="Beach", point=GeoPoint(-10, 1)))
        GeoCheck.expect(place, FoundPlace(GeoPoint(-10, 1)), "a stop in the south is a place")
        GeoCheck.expect(service.visit(Stop(name="Harbor", point=GeoPoint(10, 1))), FoundNothing(), "a stop in the north finds nothing")
        GeoCheck.expect(service.nearest([GeoPoint(12, 1), GeoPoint(-12, 2)]), GeoPoint(-12, 2), "the first southern point of a list")
        GeoCheck.expect(service.nearest([GeoPoint(12, 1)]), None, "no southern point")

        # C++ calls the Python tracker, which receives and returns the app's GeoPoint.
        GeoCheck.expect(service.follow(EastTracker(1.5), GeoPoint(-5, 10)), GeoPoint(-5, 11.5), "a point the Python tracker moved east")

        # The adapter rejects an argument outside the map before the call, the C++ adapter rejects a result outside the map, and a tracker that leaves the map fails the call.
        GeoCheck.expect_conversion_failure(lambda: service.move(GeoPoint(-95, 0), 1), "an argument outside the map")
        GeoCheck.expect_conversion_failure(lambda: service.move("home", 1), "an argument that is not a GeoPoint")
        GeoCheck.expect_conversion_failure(lambda: service.move(GeoPoint(89.5, 0), 222000), "a result outside the map")
        GeoCheck.expect_conversion_failure(lambda: service.follow(EastTracker(200), GeoPoint(0, 0)), "a tracker result outside the map")
        GeoCheck.expect_conversion_failure(lambda: service.nearest([GeoPoint(-12, 2), GeoPoint(0, 190)]), "a list element outside the map")

        # A Distance crosses as a plain float64, directly, in a record, as an optional value and through an odometer that C++ calls.
        leg = service.leg(Distance(1000), Distance(250))
        GeoCheck.expect(leg, Leg(length=Distance(1000), detour=Distance(250)), "a leg holding two distances")
        GeoCheck.expect(service.leg(Distance(1000), None).detour, None, "a leg with no detour")
        GeoCheck.expect(service.remaining(leg, Distance(400)), Distance(850), "the distance left")
        GeoCheck.expect(service.measure(TripOdometer(100), Distance(50)), Distance(150), "a distance the Python odometer added")
        GeoCheck.expect(service.walked(), Distance(150), "the distance walked")
        GeoCheck.expect_conversion_failure(lambda: service.remaining(leg, Distance(-1)), "a negative argument")
        GeoCheck.expect_conversion_failure(lambda: service.remaining(leg, Distance(2000)), "a negative result")
        GeoCheck.expect_conversion_failure(lambda: service.measure(TripOdometer(-100), Distance(50)), "a negative odometer result")
        print("Python external types passed")


if __name__ == "__main__":
    asyncio.run(GeoCheck().run())
