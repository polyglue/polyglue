import asyncio
import typing
from collections.abc import Callable

from polyglue_support.cancellation_source import CancellationSource
from polyglue_support.cancellation_token import CancellationToken
from polyglue_support.error import PolyGlueError
from polyglue_support.native_binary import NativeBinary
from polyglue_support.reference import Token
from polyglue_support.status import PolyGlueStatus


# One async call a coroutine awaits. The call observes the token of its own source, which a cancelled task and a declared token both request. The thread that retires the native operation decodes the result and hands the outcome to the loop the call started on.
class AsyncCall[T]:
    def __init__(self, decode: Callable[[list[int], list[bytes | None]], T], declared: CancellationToken | None) -> None:
        self.loop = asyncio.get_running_loop()
        self.future: asyncio.Future[T] = self.loop.create_future()
        self.decode = decode
        self.value: T | None = None
        self.source = CancellationSource()
        self.token = self.source.token()
        self.observer: Token | None = None
        # The call keeps its own reference to the declared token, because the application may release its own while the call runs.
        self.declared = declared.retain() if declared is not None else None

        if self.declared is not None:
            status, observer = NativeBinary.open().cancel_link(self.declared.polyglue_token, self.source.polyglue_token)
            PolyGlueError.check(status)
            self.observer = observer

    # Decodes the result on the native thread that delivers it, under the interpreter lock. Native code reports any other exception of the decoding as an invalid descriptor.
    def materialize(self, words: list[int], values: list[bytes | None]) -> int:
        try:
            self.value = self.decode(words, values)
        except PolyGlueError as error:
            return error.status

        return PolyGlueStatus.OK

    # The implementation can see the declared token cancelled and complete before the request reaches the source of the call, and that success never wins. A token released with its call answers nothing, so the outcome stays as it is.
    def declared_cancelled(self) -> bool:
        if self.declared is None:
            return False

        try:
            return self.declared.is_cancelled
        except PolyGlueError:
            return False

    # A loop that closed has no coroutine left to resume, so its outcome is dropped.
    def complete(self, status: int, message: str | None) -> None:
        if status == PolyGlueStatus.OK and self.declared_cancelled():
            status = PolyGlueStatus.CANCELLED

        try:
            self.loop.call_soon_threadsafe(self.settle, status, message)
        except RuntimeError:
            return

    def settle(self, status: int, message: str | None) -> None:
        if self.future.done():
            return

        if status == PolyGlueStatus.OK:
            self.future.set_result(typing.cast(T, self.value))
            return

        self.future.set_exception(PolyGlueError(PolyGlueStatus.of(status), message))

    # Awaits the outcome of a started call. A cancelled task requests the call's source, and the native operation observes it.
    async def result(self, started: int) -> T:
        try:
            PolyGlueError.check(started)
            return await self.future
        except asyncio.CancelledError:
            self.source.cancel()
            raise
        finally:
            self.close()

    def close(self) -> None:
        observer = self.observer
        self.observer = None

        if observer is not None:
            NativeBinary.open().cancel_observer_release(observer)

        if self.declared is not None:
            self.declared.release()

        self.token.release()
        self.source.release()
