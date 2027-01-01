import asyncio
import itertools
from collections.abc import Callable

from east_tracker import EastTracker
from geo.found import Found, FoundNothing, FoundPlace
from geo.leg import Leg
from geo.location_service import LocationService
from geo.marker_board import MarkerBoard
from geo.route_guide import RouteGuide
from geo.span import Span
from geo.stop import Stop
from last_marker_picker import LastMarkerPicker
from maps.distance import Distance
from maps.geo_point import GeoPoint
from maps.marker import Marker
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
        await self.check_routes(GeoPoint(-23.5, -46.5), GeoPoint(-22.5, -46.5))
        await self.check_markers(GeoPoint(-23.5, -46.5))
        print("Python external types passed")

    # The app's types cross in lists, in a generic record, through a callback and in a stream.
    async def check_routes(self, home: GeoPoint, office: GeoPoint) -> None:
        guide = RouteGuide.create()
        ends = guide.ends([home, GeoPoint(-23, -46.5), office])
        GeoCheck.expect(ends, Span(start=home, end=office), "the ends of a route")
        GeoCheck.expect(guide.reversed(ends), Span(start=office, end=home), "the ends the other way round")
        GeoCheck.expect(list(guide.legs(Distance(900), 200)), [Distance(700), Distance(200)], "a distance split into legs")
        GeoCheck.expect(guide.total([Distance(300), Distance(150)]), Distance(450), "the total of a list of distances")
        GeoCheck.expect(guide.walk(home, lambda point, walked: GeoPoint(point.latitude, point.longitude + walked.meters / 100)), GeoPoint(-23.5, -43.5), "a walk the Python callback moved east")
        GeoCheck.expect_conversion_failure(lambda: guide.reversed(Span(start=home, end=GeoPoint(-95, 0))), "a generic record that leaves the map")
        GeoCheck.expect_conversion_failure(lambda: guide.legs(Distance(900), 1000), "a list result with a negative distance")
        GeoCheck.expect_conversion_failure(lambda: guide.total([Distance(300), Distance(-1)]), "a negative distance in a list")
        GeoCheck.expect_conversion_failure(lambda: guide.walk(home, lambda point, walked: GeoPoint(point.latitude, 200)), "a callback result outside the map")

        points = [point async for point in guide.trail(home, 20)]
        GeoCheck.expect(points, [GeoPoint(-22.5 + step, -46.5) for step in range(20)], "the points of a stream")

        try:
            _ = [point async for point in guide.trail(GeoPoint(88, 0), 5)]
        except PolyGlueError as error:
            GeoCheck.expect(error.status, PolyGlueStatus.CONVERSION_FAILED, "a stream that leaves the map")
            return

        raise AssertionError("The check failed: a stream that leaves the map ended without an error")

    # A marker stays the same live object of its owner, so a tap from any side reaches the code of the side that made it.
    async def check_markers(self, home: GeoPoint) -> None:
        board = MarkerBoard.create()
        taps = itertools.count(1)
        flag = Marker("Flag", lambda: next(taps))
        placed = board.place(flag)
        GeoCheck.expect((placed.title, placed.tap(), flag.tap()), ("Flag", 1, 2), "a tap through C++ reaches the Python marker")

        tower = board.place(board.landmark("Tower"))
        GeoCheck.expect(tower.tap(), 1, "a tap of a C++ marker")
        GeoCheck.expect(board.tap_all([flag, tower]), 5, "a list of markers of both sides")
        found = board.find("Tower")
        GeoCheck.expect(found is not None and found.tap(), 3, "a found marker")
        GeoCheck.expect(board.find("Bridge"), None, "no such marker")

        pin = board.pin(flag, home)
        GeoCheck.expect((pin.marker.title, pin.point), ("Flag", home), "a pinned marker")
        GeoCheck.expect(board.unpin(pin).tap(), 4, "a marker taken from its pin")
        GeoCheck.expect((await board.last()).title, "Tower", "the last marker from an async call")
        GeoCheck.expect([marker.title async for marker in board.tour()], ["Flag", "Tower"], "the markers of a stream")
        GeoCheck.expect(board.pick_with(LastMarkerPicker()).tap(), 4, "the marker the Python picker chose")
        dressed = board.dress(lambda marker: Marker(f"Big {marker.title}", marker.tap))
        GeoCheck.expect((dressed.title, dressed.tap()), ("Big Tower", 5), "the marker a Python callback dressed")
        GeoCheck.expect((await board.order(LastMarkerPicker(), "Bridge")).tap(), 1, "a marker the Python picker made")

        GeoCheck.expect_conversion_failure(lambda: board.place(Marker("", lambda: 0)), "an argument without a title")
        GeoCheck.expect_conversion_failure(lambda: board.place("Flag"), "an argument that is not a Marker")
        GeoCheck.expect_conversion_failure(lambda: board.landmark(""), "a result without a title")
        GeoCheck.expect_conversion_failure(lambda: board.tap_all([flag, Marker("", lambda: 0)]), "a list element without a title")

        try:
            _ = await board.order(LastMarkerPicker(), "")
            raise AssertionError("The check failed: a picker result without a title")
        except PolyGlueError as error:
            GeoCheck.expect(error.status, PolyGlueStatus.CONVERSION_FAILED, "a picker result without a title")

        board.clear()
        GeoCheck.expect(flag.tap(), 5, "a refused call taps nothing")


if __name__ == "__main__":
    asyncio.run(GeoCheck().run())
