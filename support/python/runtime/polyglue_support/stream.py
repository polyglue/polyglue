import typing
import weakref
from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import Token
from polyglue_support.status import PolyGlueStatus
from polyglue_support.stream_watch import StreamWatch

ITEM = 1

type Take[T] = Callable[[Token], tuple[int, int, int, T | None, str | None]]


# A native stream as an async iterator. It owns the source until the first iteration subscribes, then the subscription, and it requests one item at a time, so the producer never runs ahead of the loop. Each event is taken on the loop's thread, and a watch notification from any thread wakes it when no event is ready.
class PolyGlueStream[T]:
    def __init__(self, source: Token, take: Take[T]) -> None:
        self.take = take
        self.requested = False
        self.finished = False
        self.watch = StreamWatch()
        # The finalizer shares these holders, so the collector releases the source or cancels the subscription the stream still holds.
        self.sources: list[Token | None] = [source]
        self.subscriptions: list[Token | None] = [None]
        self.finalizer = weakref.finalize(self, PolyGlueStream.discard, self.sources, self.subscriptions)
        self.check(NativeBinary.open().host_hold(source))

    def __aiter__(self) -> "PolyGlueStream[T]":
        return self

    # A cancelled wait leaves the request and the watch in place, so the next call goes on with the same item.
    async def __anext__(self) -> T:
        if self.finished:
            raise StopAsyncIteration

        subscription = self.subscribe()
        native = NativeBinary.open()

        while True:
            if not self.requested:
                self.check(native.stream_request(subscription, 1))
                self.requested = True

            try:
                status, kind, terminal, item, message = self.take(subscription)
            except BaseException:
                # The item was consumed even though its adapter failed, so the next call requests another one.
                self.requested = False
                raise

            if status == PolyGlueStatus.NOT_READY:
                await self.watch.wait(lambda signal: native.stream_watch(subscription, signal))

                # Another task may have closed the stream during the wait.
                if self.finished:
                    raise StopAsyncIteration

                continue

            self.requested = False
            self.check(status)

            if kind == ITEM:
                return typing.cast(T, item)

            self.release()

            if terminal != PolyGlueStatus.OK:
                raise PolyGlueError(PolyGlueStatus.of(terminal), message)

            raise StopAsyncIteration

    async def __aenter__(self) -> "PolyGlueStream[T]":
        return self

    async def __aexit__(self, *details: object) -> None:
        self.release()

    # Stops early: the subscription is cancelled, so the producer's next item fails and it stops.
    async def aclose(self) -> None:
        self.release()

    # Releases the source or cancels the subscription at once and ends the iteration of a task that waits for an item. Calling it again does nothing.
    def release(self) -> None:
        self.finished = True
        self.finalizer()
        self.watch.wake()

    # The first iteration consumes the source, so a stream subscribes once.
    def subscribe(self) -> Token:
        subscription = self.subscriptions[0]

        if subscription is not None:
            return subscription

        source = self.sources[0]

        if source is None:
            raise PolyGlueError(PolyGlueStatus.STALE_HANDLE)

        self.sources[0] = None
        status, subscription = NativeBinary.open().stream_subscribe(source)
        self.check(status)
        self.subscriptions[0] = subscription
        return subscription

    def check(self, status: int) -> None:
        if status != PolyGlueStatus.OK:
            self.release()
            raise PolyGlueError(PolyGlueStatus.of(status))

    @staticmethod
    def discard(sources: list[Token | None], subscriptions: list[Token | None]) -> None:
        native = NativeBinary.open()
        source = sources[0]
        subscription = subscriptions[0]
        sources[0] = None
        subscriptions[0] = None

        if source is not None:
            native.stream_release(source)

        if subscription is not None:
            native.stream_cancel(subscription)
            native.stream_release(subscription)
