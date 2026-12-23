import asyncio
from collections.abc import AsyncIterable, Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.loop_task import LoopTask
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import Token
from polyglue_support.status import PolyGlueStatus
from polyglue_support.stream_watch import StreamWatch

type Offer[T] = Callable[[Token, T], int]


# Pumps the async iterable a Python implementation returned into a new native stream, whose source native code owns. The pump runs as a task on the implementation's event loop, offers each item only when the subscriber has demand and stops when the subscriber leaves. It ends its stream exactly once, with HOST_LOST when the loop closes first.
class StreamProducer[T]:
    def __init__(self, loop: asyncio.AbstractEventLoop, token: Token, items: AsyncIterable[T], offer: Offer[T]) -> None:
        self.loop = loop
        self.token: Token | None = token
        self.items = items
        self.offer = offer
        self.demand = StreamWatch()
        self.task: asyncio.Task[PolyGlueStatus] | None = None
        self.closing = False

    # Called on the native thread that runs the operation. It returns the source ticket native code takes over, and a closed loop fails the operation.
    @staticmethod
    def produce(loop: asyncio.AbstractEventLoop, items: AsyncIterable[T], offer: Offer[T]) -> list[int]:
        if not isinstance(items, AsyncIterable):
            raise TypeError(f"Expected an async iterable, got {type(items).__name__}")

        native = NativeBinary.open()
        status, token, source = native.stream_create()
        PolyGlueError.check(status)
        producer = StreamProducer(loop, token, items, offer)

        try:
            loop.call_soon_threadsafe(producer.spawn)
        except RuntimeError:
            producer.abandon()
            native.stream_release(source)
            raise PolyGlueError(PolyGlueStatus.HOST_LOST, "The event loop of the Python implementation is closed") from None

        return list(source)

    def spawn(self) -> None:
        LoopTask.start(self.loop, self.pump(self.token), self.finish, self.abandon)

    # Offers every item and returns OK, or CANCELLED when the subscriber went away. An async generator that stopped early runs its finally blocks now instead of when the collector frees it.
    async def pump(self, token: Token) -> PolyGlueStatus:
        native = NativeBinary.open()
        self.task = asyncio.current_task()
        PolyGlueError.check(native.stream_producer_cancel_watch(token, self.leave))
        iterator = aiter(self.items)

        try:
            async for item in iterator:
                offered = self.offer(token, item)

                while offered == PolyGlueStatus.NOT_READY:
                    await self.demand.wait(lambda signal: native.stream_producer_watch(token, signal))
                    offered = self.offer(token, item)

                if offered == PolyGlueStatus.CANCELLED:
                    return PolyGlueStatus.CANCELLED

                PolyGlueError.check(offered)

            return PolyGlueStatus.OK
        finally:
            self.closing = True
            close = getattr(iterator, "aclose", None)

            if close is not None:
                await close()

    # The subscriber left, which any thread may report. A loop that closed has no pump left to stop.
    def leave(self) -> None:
        try:
            self.loop.call_soon_threadsafe(self.stop)
        except RuntimeError:
            return

    # Interrupts the generator's own work. A pump that already closes its generator lets the finally blocks run to their end.
    def stop(self) -> None:
        if self.task is not None and not self.closing:
            self.task.cancel()

    # A failure passes the text of its exception to the reader, a PolyGlueError keeps its status and any other exception is a provider failure.
    def finish(self, task: asyncio.Task[PolyGlueStatus]) -> None:
        if task.cancelled():
            self.end(PolyGlueStatus.CANCELLED)
            return

        error = task.exception()

        if error is None:
            self.end(task.result())
            return

        self.end(*PolyGlueError.describe(error))

    def abandon(self) -> None:
        self.end(PolyGlueStatus.HOST_LOST, "The event loop of the Python implementation is closed")

    # A subscriber that cancelled already ended the stream, so its end changes nothing.
    def end(self, status: PolyGlueStatus, message: str | None = None) -> None:
        token = self.token
        self.token = None

        if token is None:
            return

        native = NativeBinary.open()

        if message is None:
            native.stream_end(token, status)
        else:
            native.stream_fail(token, status, message)

        native.stream_release(token)

    # A loop that closes drops a pump it never started.
    def __del__(self) -> None:
        self.abandon()
