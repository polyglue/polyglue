from polyglue_support.loop_watch import LoopWatch
from polyglue_support.native_binary import NativeBinary


# A native stream as an async iterator, which is all the generated hints name. It asks for one item at a time, so the producer never runs ahead of the loop. The collector ends a stream that nobody reads, which stops its producer.
class PolyGlueStream[T]:
    def __init__(self, reader: object) -> None:
        self.reader = reader
        self.watch = LoopWatch()

    def __aiter__(self) -> "PolyGlueStream[T]":
        return self

    # A cancelled wait keeps its place, so the next call goes on with the same item.
    async def __anext__(self) -> T:
        native = NativeBinary.open()
        await self.watch.wait(lambda signal: native.stream_watch(self.reader, signal))
        return native.stream_next(self.reader)

    # Stops early like an async generator: the producer hears it at once, and a task that waits for an item ends its loop.
    async def aclose(self) -> None:
        NativeBinary.open().stream_close(self.reader)
        self.watch.wake()
