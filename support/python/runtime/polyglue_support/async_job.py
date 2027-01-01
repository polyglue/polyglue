import asyncio
from collections.abc import Awaitable, Callable
from functools import partial

from polyglue_support.loop_task import LoopTask
from polyglue_support.native_binary import NativeBinary


# Runs the async operations that native code starts on Python code. Native code gives each one a job, which ends once.
class AsyncJob:
    # Called on the native thread that starts the operation.
    @staticmethod
    def start(loop: asyncio.AbstractEventLoop, job: object, function: Callable[..., Awaitable[object]], arguments: tuple[object, ...]) -> None:
        LoopTask.start(loop, partial(AsyncJob.run, job, function, arguments), partial(NativeBinary.open().job_fail, job))

    @staticmethod
    async def run(job: object, function: Callable[..., Awaitable[object]], arguments: tuple[object, ...]) -> None:
        native = NativeBinary.open()

        try:
            # Nobody waits for a call that was cancelled before it started.
            if native.job_cancelled(job):
                raise asyncio.CancelledError

            native.job_complete(job, await function(*arguments))
        except BaseException as error:
            native.job_fail(job, error)

            # A cancelled task or an exit of the process goes on after the caller knows.
            if not isinstance(error, Exception):
                raise
