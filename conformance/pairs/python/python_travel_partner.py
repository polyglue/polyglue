import asyncio
from collections.abc import Sequence

from pairs.journey import Journey
from pairs.travel_partner import TravelPartner
from python_distance import PythonDistance
from python_mark import PythonMark
from rails.gauge import Gauge
from rails.rail import Rail
from roads.road import Road
from units.span import Span
from units.width import Width


# The partner that Python implements for external types and the types of other modules.
class PythonTravelPartner(TravelPartner):
    def __init__(self) -> None:
        self.kept: PythonMark | None = None

    def next_mark(self, mark: PythonMark) -> PythonMark:
        self.kept = PythonTravelPartner.follow(mark)
        return self.kept

    def kept_mark(self) -> PythonMark:
        if self.kept is None:
            raise RuntimeError("The Python partner holds no mark")

        return self.kept

    async def later_mark(self, mark: PythonMark) -> PythonMark:
        await asyncio.sleep(0.001)
        return PythonTravelPartner.follow(mark)

    def wrong_mark(self) -> PythonMark:
        return PythonMark("wrong", -1.0)

    def twice(self, length: PythonDistance) -> PythonDistance:
        return PythonDistance(length.meters * 2)

    def twice_all(self, spans: Sequence[Span], extra: PythonDistance | None) -> Sequence[PythonDistance | None]:
        return (*(self.twice(span.length) for span in spans), None if extra is None else self.twice(extra))

    def widen(self, way: Road) -> Road:
        return Road(way.name + "+", Span(way.span.start, self.twice(way.span.length)))

    async def wrong_gauge(self, gauge: Gauge) -> Gauge:
        await asyncio.sleep(0.001)
        return Gauge(Width(PythonDistance(-1.0)))

    def combine(self, way: Road, rail: Rail) -> Span:
        return Span(way.span.start, PythonDistance(way.span.length.meters + rail.span.length.meters))

    def plan(self, way: Road, rail: Rail) -> Journey:
        return Journey(way, rail, PythonDistance(self.combine(way, rail).length.meters + rail.gauge.meters))

    @staticmethod
    def follow(mark: PythonMark) -> PythonMark:
        return PythonMark(mark.label + "+", mark.weight * 2)
