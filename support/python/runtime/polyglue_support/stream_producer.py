import asyncio
from collections.abc import AsyncIterable
from functools import partial

from polyglue_support.loop_task import LoopTask
from polyglue_support.loop_watch import LoopWatch
from polyglue_support.native_binary import NativeBinary


# Sends the items of an async iterable to a native stream. It runs as a task on the event loop of the Python code that returned the iterable, waits while the reader wants no item and stops when the reader leaves. A stream whose loop closes first ends with HOST_LOST.
class StreamProducer[T]:
    def __init__(self, loop: asyncio.AbstractEventLoop, producer: object, items: AsyncIterable[T]) -> None:
        self.loop = loop
        self.producer = producer
        self.items = items
        self.demand = LoopWatch()
        self.task: asyncio.Task[None] | None = None
        self.closing = False

    # Called on the native thread that asked for the stream.
    @staticmethod
    def start(loop: asyncio.AbstractEventLoop, producer: object, items: object) -> None:
        if not isinstance(items, AsyncIterable):
            raise TypeError(f"Expected an async iterable, got {type(items).__name__}")

        LoopTask.start(loop, StreamProducer(loop, producer, items).run, partial(NativeBinary.open().producer_fail, producer))

    async def run(self) -> None:
        native = NativeBinary.open()

        try:
            self.task = asyncio.current_task()
            native.producer_on_cancel(self.producer, self.leave)
            await self.send()
            native.producer_end(self.producer)
        except BaseException as error:
            native.producer_fail(self.producer, error)

            # A cancelled task or an exit of the process goes on after the caller knows.
            if not isinstance(error, Exception):
                raise

    # An async generator that stops early runs its finally blocks now instead of when the collector frees it.
    async def send(self) -> None:
        native = NativeBinary.open()
        iterator = aiter(self.items)

        try:
            async for item in iterator:
                native.producer_offer(self.producer, item)

                while not native.producer_push(self.producer):
                    await self.demand.wait(lambda signal: native.producer_watch(self.producer, signal))
        finally:
            self.closing = True
            close = getattr(iterator, "aclose", None)

            if close is not None:
                await close()

    # The reader left, which any thread may report. A loop that closed has no task left to stop.
    def leave(self) -> None:
        try:
            self.loop.call_soon_threadsafe(self.stop)
        except RuntimeError:
            return

    # Interrupts the generator's own work. One that already closes runs its finally blocks to their end.
    def stop(self) -> None:
        if self.task is not None and not self.closing:
            self.task.cancel()
