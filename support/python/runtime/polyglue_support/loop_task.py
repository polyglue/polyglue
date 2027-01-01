import asyncio
import weakref
from collections.abc import Callable, Coroutine
from functools import partial

from polyglue_support.error import PolyGlueError
from polyglue_support.loop_keeper import LoopKeeper
from polyglue_support.status import PolyGlueStatus


# Work that native code waits for, owned by the event loop that runs it: first by the callback that starts it, then by the keeper of the loop, because a loop holds its tasks only weakly. A loop that closes drops both, and this owner then reports work that can no longer finish.
class LoopTask:
    def __init__(self, function: Callable[[], Coroutine[object, object, None]], lost: Callable[[PolyGlueError], None]) -> None:
        self.function = function
        self.lost = lost
        self.task: asyncio.Task[None] | None = None

    # Runs a coroutine function on an event loop, called from any thread. Work for a loop that already closed is lost at once.
    @staticmethod
    def start(loop: asyncio.AbstractEventLoop, function: Callable[[], Coroutine[object, object, None]], lost: Callable[[PolyGlueError], None]) -> None:
        try:
            loop.call_soon_threadsafe(LoopTask(function, lost).spawn, loop)
        except RuntimeError:
            return

    def spawn(self, loop: asyncio.AbstractEventLoop) -> None:
        keeper = LoopKeeper.of(loop)
        keeper.work.add(self)
        self.task = loop.create_task(self.function())
        # The task refers to this owner and its keeper weakly, because a strong reference would keep them alive after the loop dropped them.
        reference: weakref.ref[LoopTask] = weakref.ref(self)
        self.task.add_done_callback(partial(LoopTask.finish, reference, weakref.ref(keeper)))

    @staticmethod
    def finish(reference: "weakref.ref[LoopTask]", holder: weakref.ref[LoopKeeper], task: asyncio.Task[None]) -> None:
        owner = reference()
        keeper = holder()

        if owner is not None and keeper is not None:
            keeper.work.discard(owner)

    def __del__(self) -> None:
        if self.task is None or not self.task.done():
            self.lost(PolyGlueError(PolyGlueStatus.HOST_LOST, "The event loop of the Python implementation is closed"))
