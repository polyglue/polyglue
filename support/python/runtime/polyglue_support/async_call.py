import asyncio
from collections.abc import Callable, Coroutine

from polyglue_support.loop_watch import LoopWatch
from polyglue_support.native_binary import NativeBinary


# The calls of async operations that native code runs.
class AsyncCall:
    # The coroutine function of an operation, whose start gives the pending call.
    @staticmethod
    def function(start: Callable[..., object]) -> Callable[..., Coroutine[object, object, object]]:
        async def call(*arguments: object, **names: object) -> object:
            return await AsyncCall.result(start(*arguments, **names))

        call.__name__ = call.__qualname__ = start.__name__
        return call

    # The thread that finishes the call wakes the event loop, which then reads the result. A cancelled task cancels the call.
    @staticmethod
    async def result(pending: object) -> object:
        native = NativeBinary.open()

        try:
            await LoopWatch().wait(lambda signal: native.async_watch(pending, signal))
        except asyncio.CancelledError:
            native.async_cancel(pending)
            raise

        return native.async_result(pending)
