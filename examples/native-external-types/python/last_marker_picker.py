import itertools
from collections.abc import Sequence

from geo.marker_picker import MarkerPicker
from maps.marker import Marker


# Picks the last marker of the board and makes markers that count their own taps.
class LastMarkerPicker(MarkerPicker):
    def pick(self, markers: Sequence[Marker]) -> Marker:
        return markers[-1]

    async def create(self, title: str) -> Marker:
        taps = itertools.count(1)
        return Marker(title, lambda: next(taps))
