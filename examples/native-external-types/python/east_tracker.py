from geo.tracker import Tracker
from maps.geo_point import GeoPoint


# Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
class EastTracker(Tracker):
    def __init__(self, degrees: float) -> None:
        self.degrees = degrees

    def report(self, point: GeoPoint) -> GeoPoint:
        if not isinstance(point, GeoPoint):
            raise TypeError(f"The tracker received {type(point).__name__}")

        return GeoPoint(point.latitude, point.longitude + self.degrees)
