import asyncio
from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Waits for the native watch of one side of a stream. The native side holds one watch at a time and it outlives a cancelled wait, so the next wait joins the armed watch instead of arming another. It never refers to its stream, so the collector still releases a stream nobody reads.
class StreamWatch:
    def __init__(self) -> None:
        self.armed = False
        self.waiter: asyncio.Future[None] | None = None

    # The watch may fire on any thread, before arming it returns too, so the waiter is in place first.
    async def wait(self, arm: Callable[[Callable[[], None]], int]) -> None:
        if self.waiter is not None and not self.waiter.done():
            raise PolyGlueError(PolyGlueStatus.INVALID_STATE, "Another task already waits for the next item of this stream")

        waiter: asyncio.Future[None] = asyncio.get_running_loop().create_future()
        self.waiter = waiter

        if not self.armed:
            self.armed = True
            status = arm(self.signal)

            if status != PolyGlueStatus.OK:
                self.armed = False
                self.waiter = None
                raise PolyGlueError(PolyGlueStatus.of(status))

        await waiter

    def signal(self) -> None:
        self.armed = False
        self.wake()

    # Wakes the waiting task from any thread. A loop that closed has no task left to wake.
    def wake(self) -> None:
        waiter = self.waiter
        self.waiter = None

        if waiter is None:
            return

        try:
            waiter.get_loop().call_soon_threadsafe(StreamWatch.settle, waiter)
        except RuntimeError:
            return

    @staticmethod
    def settle(waiter: asyncio.Future[None]) -> None:
        if not waiter.done():
            waiter.set_result(None)
