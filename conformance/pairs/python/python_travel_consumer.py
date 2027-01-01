from collections.abc import Awaitable

from pairs.journey import Journey
from pairs.travel_partner import TravelPartner
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from python_distance import PythonDistance
from python_mark import PythonMark
from python_recorder import PythonRecorder
from rails.gauge import Gauge
from rails.rail import Rail
from roads.road import Road
from units.span import Span
from units.width import Width


# Passes the classes of the app and the types of other modules to a partner from Python and records each passed case.
class PythonTravelConsumer:
    def __init__(self, partner: TravelPartner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    async def verify(self) -> None:
        await self.verify_types()
        self.verify_modules()

    async def verify_types(self) -> None:
        partner = self.partner
        self.require_type(partner.next_mark(PythonMark("pin", 1.5)) == PythonMark("pin+", 3.0), "descriptor-resolution")
        spans = (Span("a", PythonDistance(1.0)), Span("b", PythonDistance(2.5)))
        every = partner.twice_all(spans, PythonDistance(4.0)) == (PythonDistance(2.0), PythonDistance(5.0), PythonDistance(8.0))
        some = partner.twice_all(spans, None) == (PythonDistance(2.0), PythonDistance(5.0), None)
        self.require_type(every and some, "both-conversions")
        sent = self.recorder.failure(lambda: partner.next_mark(PythonMark("pin", -1.0)))
        received = self.recorder.failure(partner.wrong_mark)
        self.require_type(sent == PolyGlueStatus.CONVERSION_FAILED and received == PolyGlueStatus.CONVERSION_FAILED and await self.rejects_records(), "invalid-input")
        later = await partner.later_mark(PythonMark("late", 2.0))
        self.require_type(partner.kept_mark() == PythonMark("pin+", 3.0) and later == PythonMark("late+", 4.0), "lifetime")
        self.require_type(partner.twice(PythonDistance(21.5)) == PythonDistance(43.0), "separate-module-import")

    # Records of other modules hold a distance that its adapter rejects, in a call and in an async argument and result.
    async def rejects_records(self) -> bool:
        wrong = Road("A1", Span("north", PythonDistance(-1.0)))
        sent = self.recorder.failure(lambda: self.partner.widen(wrong))
        started = await self.failure(self.partner.wrong_gauge(Gauge(Width(PythonDistance(-1.0)))))
        received = await self.failure(self.partner.wrong_gauge(Gauge(Width(PythonDistance(1.0)))))
        return sent == started == received == PolyGlueStatus.CONVERSION_FAILED

    def verify_modules(self) -> None:
        way = Road("A1", Span("north", PythonDistance(10.0)))
        rail = Rail(PythonDistance(1.5), Span("south", PythonDistance(3.0)))
        self.require_module(self.partner.twice_all((way.span, rail.span), None) == (PythonDistance(20.0), PythonDistance(6.0), None), "imports")
        self.require_module(self.partner.widen(way) == Road("A1+", Span("north", PythonDistance(20.0))), "aliases")
        self.require_module(self.partner.combine(way, rail) == Span("north", PythonDistance(13.0)), "independent-paths")
        self.require_module(self.partner.plan(way, rail) == Journey(way, rail, PythonDistance(14.5)), "dependency-graph")

    @staticmethod
    async def failure(operation: Awaitable[object]) -> PolyGlueStatus:
        try:
            await operation
        except PolyGlueError as error:
            return error.status

        return PolyGlueStatus.OK

    def require_type(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"external-types.external.{name}", "custom-type")

    def require_module(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"modules.module.{name}", "input-output")
