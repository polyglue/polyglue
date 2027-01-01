from geo.marker_handle import MarkerHandle

from maps.app_marker_handle import AppMarkerHandle
from maps.marker import Marker


# Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
class MarkerAdapter:
    @staticmethod
    def to_representation(value: Marker) -> MarkerHandle:
        if not isinstance(value, Marker):
            raise TypeError(f"Expected a Marker, got {type(value).__name__}")

        MarkerAdapter.validated(value.title)
        return AppMarkerHandle(value)

    @staticmethod
    def from_representation(value: MarkerHandle) -> Marker:
        return Marker(MarkerAdapter.validated(value.title()), value.tap)

    @staticmethod
    def validated(title: str) -> str:
        if not title:
            raise ValueError("The marker has no title")

        return title
