import asyncio
import contextvars
import weakref
from typing import ClassVar

# The seconds after which the timer of a loop starts again. Some loops count a delay in milliseconds of 32 bits, so a single timer cannot wait forever.
RENEWAL: float = 60 * 60


# Holds the work of one event loop. Only a timer of the loop refers to this keeper, so a loop that closes drops the keeper with the work it still holds. Each loop has one timer, because some loops keep a cancelled timer until its time comes.
class LoopKeeper:
    keepers: ClassVar[weakref.WeakKeyDictionary[asyncio.AbstractEventLoop, weakref.ref["LoopKeeper"]]] = weakref.WeakKeyDictionary()

    def __init__(self) -> None:
        self.work: set[object] = set()

    # Finds the keeper of the loop that runs this code, or starts one.
    @staticmethod
    def of(loop: asyncio.AbstractEventLoop) -> "LoopKeeper":
        known = LoopKeeper.keepers.get(loop)
        keeper = known() if known is not None else None

        if keeper is None:
            keeper = LoopKeeper()
            keeper.wait(loop)
            LoopKeeper.keepers[loop] = weakref.ref(keeper)

        return keeper

    # The timer runs in an empty context, so it does not hold the context of the call that started it.
    def wait(self, loop: asyncio.AbstractEventLoop) -> None:
        loop.call_later(RENEWAL, self.renew, loop, context=contextvars.Context())

    # A keeper without a timer holds nothing safely, so it leaves the list and the next work starts another one.
    def renew(self, loop: asyncio.AbstractEventLoop) -> None:
        if self.work and not loop.is_closed():
            self.wait(loop)
            return

        LoopKeeper.keepers.pop(loop, None)
