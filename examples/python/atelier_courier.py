import asyncio

from atelier.api import Courier, Tool
from atelier_pencil import PythonPencil
from polyglue_support.cancellation_token import CancellationToken
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# The app's courier. Its coroutines run on the event loop that was running when it was set, whichever thread starts them.
class PythonCourier(Courier):
    # Whether a wait saw its token cancelled, which the check reads after the caller already stopped waiting.
    stopped = False

    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(0)
        return f"{parcel} delivered"

    async def weigh(self, parcel: str) -> int:
        await asyncio.sleep(0)
        raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT, f"{parcel} is too heavy")

    async def lend(self, name: str) -> Tool:
        return PythonPencil()

    async def wait(self, token: CancellationToken) -> bool:
        while not token.is_cancelled:
            await asyncio.sleep(0.001)

        PythonCourier.stopped = True
        return True
