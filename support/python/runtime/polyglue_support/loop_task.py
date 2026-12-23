import asyncio
import weakref
from collections.abc import Callable, Coroutine

# The delay of a timer that never fires, ten years in seconds.
NEVER = 10 * 365 * 24 * 60 * 60


# A task native code waits for, owned by its event loop. The loop holds only weak references to its tasks, so a timer that never fires holds this owner. Closing the loop drops its timers, and the owner then reports a task that can no longer finish.
class LoopTask[T]:
    def __init__(self, task: asyncio.Task[T], lost: Callable[[], None]) -> None:
        self.task = task
        self.lost = lost

    @staticmethod
    def start(loop: asyncio.AbstractEventLoop, coroutine: Coroutine[object, object, T], settle: Callable[[asyncio.Task[T]], None], lost: Callable[[], None]) -> None:
        task = loop.create_task(coroutine)
        # The task refers to its timer weakly, because a strong reference would keep the owner alive after the loop dropped it.
        timer = weakref.ref(loop.call_later(NEVER, LoopTask.expire, LoopTask(task, lost)))

        def finish(finished: asyncio.Task[T]) -> None:
            handle = timer()

            if handle is not None:
                handle.cancel()

            settle(finished)

        task.add_done_callback(finish)

    @staticmethod
    def expire(owner: "LoopTask[T]") -> None:
        del owner

    def __del__(self) -> None:
        if not self.task.done():
            self.lost()
