import asyncio

from atelier.api import Courier, Shelf, Tool
from atelier_pencil import PythonPencil
from polyglue_support.cancellation_token import CancellationToken
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# The app's courier. Its coroutines run on the event loop that was running when it was set, whichever thread starts them.
class PythonCourier(Courier):
    # Whether a wait saw its token cancelled, which the check reads after the caller already stopped waiting.
    stopped = False

    # The shared photo the last develop call kept.
    developed: PolyGlueData | None = None

    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(0)
        return f"{parcel} delivered"

    async def weigh(self, parcel: str) -> int:
        await asyncio.sleep(0)
        raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT, f"{parcel} is too heavy")

    async def lend(self, name: str) -> Tool:
        return PythonPencil()

    # Answers with the tool of the shelf and a Python pencil.
    async def stock(self, shelf: Shelf) -> list[Tool]:
        await asyncio.sleep(0)
        return [shelf.tool, PythonPencil()]

    # Keeps the shared photo C++ passed after the coroutine ends, and answers with a new photo one brighter.
    async def develop(self, photo: PolyGlueData) -> PolyGlueData:
        PythonCourier.developed = photo
        await asyncio.sleep(0)
        return PolyGlueData.copy(bytes(byte + 1 for byte in photo.to_bytes()))

    async def wait(self, token: CancellationToken) -> bool:
        while not token.is_cancelled:
            await asyncio.sleep(0.001)

        PythonCourier.stopped = True
        return True
