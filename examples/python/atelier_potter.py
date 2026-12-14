import asyncio
from collections.abc import AsyncIterator

from atelier.api import Point, Potter, Studio, Tool
from atelier_pencil import PythonPencil
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# The app's potter. C++ reads its async generators as streams, and they run on the event loop that was running when it was set.
class PythonPotter(Potter):
    # Whether the endless generator stopped because C++ cancelled its stream.
    stopped = False

    async def pieces(self, count: int) -> AsyncIterator[Point]:
        for index in range(count):
            await asyncio.sleep(0)
            yield Point(index, index * 10)

    async def names(self) -> AsyncIterator[str]:
        for name in ("bowl", "", "été"):
            yield name

    async def broken(self) -> AsyncIterator[int]:
        yield 1
        raise PolyGlueError(PolyGlueStatus.INVALID_STATE, "The pot broke")

    async def tools(self) -> AsyncIterator[Tool]:
        yield PythonPencil()
        yield Studio.ruler()

    async def frames(self) -> AsyncIterator[PolyGlueData]:
        for content in (b"ab", b"cde"):
            yield PolyGlueData.copy(content)

    async def endless(self) -> AsyncIterator[int]:
        value = 1

        try:
            while True:
                yield value
                value += 1
        finally:
            PythonPotter.stopped = True
