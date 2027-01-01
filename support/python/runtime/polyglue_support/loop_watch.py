import asyncio
from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# Waits on an event loop for a signal that any thread gives. Native code holds one signal at a time and it outlives a cancelled wait, so the next wait joins the armed signal instead of arming another.
class LoopWatch:
    def __init__(self) -> None:
        self.armed = False
        self.waiter: asyncio.Future[None] | None = None

    # The signal can come before arming it returns, and then nothing waits.
    async def wait(self, arm: Callable[[Callable[[], None]], None]) -> None:
        if self.waiter is not None and not self.waiter.done():
            raise PolyGlueError(PolyGlueStatus.INVALID_STATE, "Another task already waits for the next item of this stream")

        waiter: asyncio.Future[None] = asyncio.get_running_loop().create_future()
        self.waiter = waiter

        if not self.armed:
            self.armed = True

            try:
                arm(self.signal)
            except BaseException:
                self.armed = False
                self.waiter = None
                raise

        if self.waiter is waiter:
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
            waiter.get_loop().call_soon_threadsafe(LoopWatch.settle, waiter)
        except RuntimeError:
            return

    @staticmethod
    def settle(waiter: asyncio.Future[None]) -> None:
        if not waiter.done():
            waiter.set_result(None)
