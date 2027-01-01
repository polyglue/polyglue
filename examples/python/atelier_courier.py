import asyncio
from collections.abc import AsyncIterator, Sequence
from typing import ClassVar

from atelier.caption import Caption
from atelier.courier import Courier
from atelier.crowd import Crowd
from atelier.darkroom import Darkroom
from atelier.progress import Progress
from atelier.proof import Proof
from atelier.shelf import Shelf
from atelier.tool import Tool
from atelier_pencil import PythonPencil
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from polyglue_support.weak_ref import PolyGlueWeakRef


# The app's courier. Its coroutines run on the event loop that was running when it was set, whichever thread starts them.
class PythonCourier(Courier):
    # The shared photo the last develop call kept.
    developed: PolyGlueData | None = None

    # The shared photos the last mount call kept.
    mounted: ClassVar[list[PolyGlueData]] = []

    # The new photo the last mount call returned, which only the courier still owns once C++ drops the result.
    fresh_print: PolyGlueData | None = None

    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(0)
        return f"{parcel} delivered"

    async def weigh(self, parcel: str) -> int:
        await asyncio.sleep(0)
        raise PolyGlueError(PolyGlueStatus.INVALID_ARGUMENT, f"{parcel} is too heavy")

    async def lend(self, name: str) -> Tool:
        return PythonPencil()

    # Answers with the tool of the shelf and a Python pencil.
    async def stock(self, shelf: Shelf) -> list[Tool]:
        await asyncio.sleep(0)
        return [shelf.tool, PythonPencil()]

    # Completes with a Python progress callback that C++ owns.
    async def pacing(self, step: int) -> Progress:
        await asyncio.sleep(0)
        return lambda done, total: done + step <= total

    async def probe(self, legs: int, progress: Progress | None) -> int:
        await asyncio.sleep(0)
        return -1 if progress is None else sum(1 for done in range(1, legs + 1) if progress(done, legs))

    async def lineup(self, prefixes: Sequence[str]) -> list[Caption]:
        await asyncio.sleep(0)
        return [lambda title, prefix=prefix: prefix + title for prefix in prefixes]

    # Keeps the shared photos of the proofs C++ passed after the coroutine ends, and answers with the last proof mounted.
    # Reports each leg to the C++ callback, which stays valid until this coroutine completes.
    async def track(self, legs: int, progress: Progress) -> int:
        done = 0

        while done < legs and progress(done + 1, legs):
            await asyncio.sleep(0)
            done += 1

        return done

    async def members(self, crowd: Crowd) -> AsyncIterator[PolyGlueWeakRef[Darkroom]]:
        for member in crowd.members:
            yield member

    async def crowds(self, crowd: Crowd) -> AsyncIterator[Crowd]:
        yield Crowd(list(reversed(crowd.members)), crowd.rooms, crowd.lead)

    async def regroup_later(self, lead: PolyGlueWeakRef[Darkroom], crowd: Crowd) -> Crowd:
        await asyncio.sleep(0)
        return Crowd(list(reversed(crowd.members)), crowd.rooms, Success(lead))

    async def mount(self, proofs: Sequence[Proof]) -> Proof | None:
        PythonCourier.mounted = [proof.photo for proof in proofs]
        await asyncio.sleep(0)

        if not proofs:
            return None

        PythonCourier.fresh_print = PolyGlueData.copy(proofs[-1].photo.to_bytes())
        return Proof(photo=PythonCourier.fresh_print, caption=proofs[-1].caption + " mounted")

    # Keeps the shared photo C++ passed after the coroutine ends, and answers with a new photo one brighter.
    async def develop(self, photo: PolyGlueData) -> PolyGlueData:
        PythonCourier.developed = photo
        await asyncio.sleep(0)
        return PolyGlueData.copy(bytes(byte + 1 for byte in photo.to_bytes()))
