from geo.geo_point_value import GeoPointValue

from maps.geo_point import GeoPoint


# Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions.
class GeoPointAdapter:
    @staticmethod
    def to_representation(value: GeoPoint) -> GeoPointValue:
        if not isinstance(value, GeoPoint):
            raise TypeError(f"Expected a GeoPoint, got {type(value).__name__}")

        GeoPointAdapter.require_on_map(value.latitude, value.longitude)
        return GeoPointValue(latitude=value.latitude, longitude=value.longitude)

    @staticmethod
    def from_representation(value: GeoPointValue) -> GeoPoint:
        GeoPointAdapter.require_on_map(value.latitude, value.longitude)
        return GeoPoint(value.latitude, value.longitude)

    @staticmethod
    def require_on_map(latitude: float, longitude: float) -> None:
        if not (abs(latitude) <= 90 and abs(longitude) <= 180):
            raise ValueError("The point is outside the map")
