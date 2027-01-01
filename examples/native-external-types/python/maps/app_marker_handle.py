from geo.marker_handle import MarkerHandle

from maps.marker import Marker


# Lets other languages reach a marker of the app.
class AppMarkerHandle(MarkerHandle):
    def __init__(self, marker: Marker) -> None:
        self.marker = marker

    def title(self) -> str:
        return self.marker.title

    def tap(self) -> int:
        return self.marker.tap()
