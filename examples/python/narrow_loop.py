import asyncio
from collections.abc import Callable
from contextvars import Context


# An event loop with the limits of the one of Qt: it counts a delay in milliseconds of 32 bits, and it keeps the callback of a cancelled timer until its time comes.
class NarrowLoop(asyncio.SelectorEventLoop):
    def __init__(self) -> None:
        super().__init__()
        self.timers: list[tuple[Callable[..., object], tuple[object, ...]]] = []

    def call_at[*T](self, when: float, callback: Callable[[*T], object], *arguments: *T, context: Context | None = None) -> asyncio.TimerHandle:
        if (when - self.time()) * 1000 > 2**31 - 1:
            raise OverflowError("The delay exceeds 32 bits")

        self.timers.append((callback, arguments))
        return super().call_at(when, callback, *arguments, context=context)
