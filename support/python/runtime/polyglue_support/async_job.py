import asyncio
from collections.abc import Callable, Coroutine

from polyglue_support.error import PolyGlueError
from polyglue_support.loop_task import LoopTask
from polyglue_support.native_binary import NativeBinary
from polyglue_support.status import PolyGlueStatus

type Encode = Callable[[object], tuple[list[int], list[bytes | None]]]


# Runs the async operations native code starts on a Python implementation. Each one runs as a task on the event loop the implementation was set on, and the task's outcome finishes the job native code handed over. A loop that closes first ends the job with HOST_LOST.
class AsyncJob:
    # The event loop that runs the coroutines and stream pumps of an implementation or a function, taken when it is set or passed to native code. The message says what needs the running loop.
    @staticmethod
    def loop(message: str) -> asyncio.AbstractEventLoop:
        try:
            return asyncio.get_running_loop()
        except RuntimeError:
            raise PolyGlueError(PolyGlueStatus.INVALID_STATE, message) from None

    # Called on the native thread that starts the operation. A closed loop leaves the coroutine unstarted and fails the operation.
    @staticmethod
    def start(loop: asyncio.AbstractEventLoop, job: object, coroutine: Coroutine[object, object, object], encode: Encode) -> None:
        try:
            loop.call_soon_threadsafe(AsyncJob.spawn, loop, job, coroutine, encode)
        except RuntimeError:
            coroutine.close()
            raise PolyGlueError(PolyGlueStatus.HOST_LOST, "The event loop of the Python implementation is closed") from None

    @staticmethod
    def spawn(loop: asyncio.AbstractEventLoop, job: object, coroutine: Coroutine[object, object, object], encode: Encode) -> None:
        native = NativeBinary.open()

        if native.job_cancelled(job):
            coroutine.close()
            native.job_finish(job, PolyGlueStatus.CANCELLED, None, None, None)
            return

        LoopTask.start(loop, AsyncJob.run(coroutine, encode), lambda task: AsyncJob.settle(task, job), lambda: native.job_finish(job, PolyGlueStatus.HOST_LOST, None, None, "The event loop of the Python implementation is closed"))

    @staticmethod
    async def run(coroutine: Coroutine[object, object, object], encode: Encode) -> tuple[list[int], list[bytes | None]]:
        return encode(await coroutine)

    # A PolyGlueError keeps its status, and any other exception becomes a provider failure whose message is its text.
    @staticmethod
    def settle(task: asyncio.Task[tuple[list[int], list[bytes | None]]], job: object) -> None:
        native = NativeBinary.open()

        if task.cancelled():
            native.job_finish(job, PolyGlueStatus.CANCELLED, None, None, None)
            return

        error = task.exception()

        if error is None:
            words, values = task.result()
            native.job_finish(job, PolyGlueStatus.OK, words, values, None)
            return

        status, message = PolyGlueError.describe(error)
        native.job_finish(job, status, None, None, message)
