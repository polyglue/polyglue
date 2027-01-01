import asyncio
from collections.abc import Callable

from atelier.darkroom import Darkroom
from atelier.gallery import Gallery
from atelier.kiln import Kiln
from atelier.store import Store
from atelier.studio import Studio
from polyglue_support.error import PolyGlueError
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from polyglue_support.weak_ref import PolyGlueWeakRef


# Closing Python ends every reference Python still holds, so none of them reaches C++ again, and a later use attaches Python again.
class ClosedCallerChecks:
    @staticmethod
    async def run() -> None:
        ServiceRegistry.set(Store, Studio.store())
        darkroom = Darkroom.create()
        gallery = Gallery.create()
        kiln = Kiln.create()
        service = ServiceRegistry.get(Store)
        pacer = await gallery.pacing(2)
        weak = PolyGlueWeakRef(darkroom)
        unread = kiln.names()
        reading = kiln.fire(3)
        await anext(reading)
        service.put("cake", 3)

        if len(darkroom.blank(4).to_bytes()) != 4 or not pacer(0, 2) or weak.lock() is None or service.find("cake") != 3:
            raise AssertionError("Every reference works while Python is attached")

        ServiceRegistry.close(5_000)
        await ClosedCallerChecks.refused("A proxy reaches no C++ object", lambda: darkroom.blank(4))
        await ClosedCallerChecks.refused("A service reaches no implementation", lambda: service.find("cake"))
        await ClosedCallerChecks.refused("A callback reaches no C++ closure", lambda: pacer(0, 2))
        await ClosedCallerChecks.refused("A weak reference locks nothing", lambda: weak.lock())
        await ClosedCallerChecks.refused("A proxy gives no weak reference", lambda: PolyGlueWeakRef(darkroom))
        await ClosedCallerChecks.refused("An async call never starts", lambda: gallery.price("Sea"))
        await ClosedCallerChecks.refused("An unread stream has no reader", lambda: anext(unread))
        await ClosedCallerChecks.refused("An open stream asks for no item", lambda: anext(reading))

        if len(Darkroom.create().blank(4).to_bytes()) != 4 or ServiceRegistry.get(Store).find("cake") != 3:
            raise AssertionError("A later use attaches Python again")

        await ClosedCallerChecks.refused("A later use never revives an earlier reference", lambda: darkroom.blank(4))
        darkroom.release()
        weak.release()
        ServiceRegistry.clear(Store)
        print("References of a closed Python passed")

    @staticmethod
    async def refused(what: str, action: Callable[[], object]) -> None:
        status = PolyGlueStatus.OK

        try:
            result = action()

            if asyncio.iscoroutine(result) or hasattr(result, "__await__"):
                await result
        except PolyGlueError as error:
            status = error.status

        if status is not PolyGlueStatus.CLOSED_ATTACHMENT:
            raise AssertionError(f"{what} after Python closed: {status.name}")
