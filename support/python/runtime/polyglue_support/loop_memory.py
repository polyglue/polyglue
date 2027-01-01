import asyncio
import contextlib
import weakref
from functools import partial
from typing import ClassVar

from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


# The event loop of the Python code that native code runs: the one that is running when Python hands it over. An object handed over once keeps its loop, so a thread without one can hand it over again.
class LoopMemory:
    loops: ClassVar[dict[int, tuple[weakref.ref[object], asyncio.AbstractEventLoop]]] = {}

    @staticmethod
    def loop(owner: object) -> asyncio.AbstractEventLoop:
        try:
            loop = asyncio.get_running_loop()
        except RuntimeError:
            known = LoopMemory.loops.get(id(owner))

            if known is None:
                raise PolyGlueError(PolyGlueStatus.INVALID_STATE, "Hand over Python code that is async or returns a stream inside a running asyncio event loop, which then runs it") from None

            return known[1]

        # An object that takes no weak reference is not remembered.
        with contextlib.suppress(TypeError):
            LoopMemory.loops[id(owner)] = (weakref.ref(owner, partial(LoopMemory.forget, id(owner))), loop)

        return loop

    @staticmethod
    def forget(key: int, _: weakref.ref[object]) -> None:
        LoopMemory.loops.pop(key, None)
