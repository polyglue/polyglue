import asyncio
from collections.abc import AsyncIterator
from typing import ClassVar

from atelier.point import Point
from atelier.potter import Potter
from atelier.proof import Proof
from atelier.studio import Studio
from atelier.tool import Tool
from atelier_pencil import PythonPencil
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# The app's potter. C++ reads its async generators as streams, and they run on the event loop that was running when it was set.
class PythonPotter(Potter):
    # Whether the endless generator stopped because C++ cancelled its stream.
    stopped = False

    # The photos the last proofs generator streamed.
    streamed: ClassVar[list[PolyGlueData]] = []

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

    # Streams new proofs and keeps their photos, so the checks can write each one once C++ dropped every item.
    async def proofs(self) -> AsyncIterator[Proof]:
        PythonPotter.streamed = [PolyGlueData.copy(b"\x01\x02"), PolyGlueData.copy(b"\x03\x04\x05")]

        for index, photo in enumerate(PythonPotter.streamed):
            yield Proof(photo=photo, caption=f"proof {index}")

    async def frames(self) -> AsyncIterator[PolyGlueData]:
        for content in (b"ab", b"cde"):
            yield PolyGlueData.copy(content)

    # The stream is ready only after the coroutine awaits, and C++ then reads 1 to count from it.
    async def batches(self, count: int) -> AsyncIterator[int]:
        await asyncio.sleep(0)
        return self.counted(count)

    @staticmethod
    async def counted(count: int) -> AsyncIterator[int]:
        for index in range(1, count + 1):
            yield index

    async def endless(self) -> AsyncIterator[int]:
        value = 1

        try:
            while True:
                yield value
                value += 1
        finally:
            PythonPotter.stopped = True
