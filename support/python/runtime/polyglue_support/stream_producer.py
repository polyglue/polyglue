import asyncio
import typing
from collections.abc import AsyncIterable, Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import Token
from polyglue_support.status import PolyGlueStatus

type Offer[T] = Callable[[Token, T], int]


# Pumps the async iterable a Python implementation returned into a new native stream, whose source native code owns. The pump runs as a task on the implementation's event loop, offers each item only when the subscriber has demand and stops when the subscriber cancels.
class StreamProducer:
    # The pumps still running, kept here because the loop holds only weak references to its tasks.
    running: typing.ClassVar[set[asyncio.Task[PolyGlueStatus]]] = set()

    # Called on the native thread that runs the operation. It returns the source ticket native code takes over, and a closed loop fails the operation.
    @staticmethod
    def produce[T](loop: asyncio.AbstractEventLoop, items: AsyncIterable[T], offer: Offer[T]) -> list[int]:
        if not isinstance(items, AsyncIterable):
            raise TypeError(f"Expected an async iterable, got {type(items).__name__}")

        native = NativeBinary.open()
        status, producer, source = native.stream_create()
        PolyGlueError.check(status)

        try:
            loop.call_soon_threadsafe(StreamProducer.spawn, loop, producer, items, offer)
        except RuntimeError:
            native.stream_end(producer, PolyGlueStatus.HOST_LOST)
            native.stream_release(producer)
            native.stream_release(source)
            raise PolyGlueError(PolyGlueStatus.HOST_LOST, "The event loop of the Python implementation is closed") from None

        return list(source)

    @staticmethod
    def spawn[T](loop: asyncio.AbstractEventLoop, producer: Token, items: AsyncIterable[T], offer: Offer[T]) -> None:
        task = loop.create_task(StreamProducer.pump(producer, items, offer))
        StreamProducer.running.add(task)
        task.add_done_callback(lambda done: StreamProducer.finish(done, producer))

    # Offers every item and returns OK, or CANCELLED when the subscriber went away. An async generator that stopped early runs its finally blocks now instead of when the collector frees it.
    @staticmethod
    async def pump[T](producer: Token, items: AsyncIterable[T], offer: Offer[T]) -> PolyGlueStatus:
        iterator = aiter(items)

        try:
            async for item in iterator:
                offered = offer(producer, item)

                while offered == PolyGlueStatus.NOT_READY:
                    await StreamProducer.ready(producer)
                    offered = offer(producer, item)

                if offered == PolyGlueStatus.CANCELLED:
                    return PolyGlueStatus.CANCELLED

                PolyGlueError.check(offered)

            return PolyGlueStatus.OK
        finally:
            close = getattr(iterator, "aclose", None)

            if close is not None:
                await close()

    # A subscriber that cancelled already ended the stream, so its end changes nothing. A failure passes the text of its exception to the reader, a PolyGlueError keeps its status and any other exception is a provider failure.
    @staticmethod
    def finish(task: asyncio.Task[PolyGlueStatus], producer: Token) -> None:
        StreamProducer.running.discard(task)
        native = NativeBinary.open()

        if task.cancelled():
            status = PolyGlueStatus.CANCELLED
        elif (error := task.exception()) is not None:
            status = error.status if isinstance(error, PolyGlueError) else PolyGlueStatus.PROVIDER_FAILED
            native.stream_fail(producer, status, str(error))
            native.stream_release(producer)
            return
        else:
            status = task.result()

        native.stream_end(producer, status)
        native.stream_release(producer)

    # Waits until the producer has demand or its subscriber goes away. The notification may arrive on any thread, before the watch returns too.
    @staticmethod
    async def ready(producer: Token) -> None:
        loop = asyncio.get_running_loop()
        woken: asyncio.Future[None] = loop.create_future()

        # A loop that closed has no pump left to wake.
        def signal() -> None:
            try:
                loop.call_soon_threadsafe(StreamProducer.wake, woken)
            except RuntimeError:
                return

        PolyGlueError.check(NativeBinary.open().stream_producer_watch(producer, signal))
        await woken

    @staticmethod
    def wake(woken: asyncio.Future[None]) -> None:
        if not woken.done():
            woken.set_result(None)
