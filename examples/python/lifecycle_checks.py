import asyncio
import contextlib
import copy
import gc
import pickle
import sys
import threading
import time
import weakref
from collections.abc import AsyncIterator, Callable, Sequence

from atelier.courier import Courier
from atelier.crowd import Crowd
from atelier.darkroom import Darkroom
from atelier.film_lab import FilmLab
from atelier.gallery import Gallery
from atelier.guest import Guest
from atelier.mood import Mood
from atelier.point import Point
from atelier.profile import Profile
from atelier.projector import Projector
from atelier.reel import Reel
from atelier.shape import ShapeCircle
from atelier.sharing import Sharing
from atelier.shelf import Shelf
from atelier.studio import Studio
from atelier.tool import Tool
from atelier.toolbox import Toolbox
from atelier_courier import PythonCourier
from atelier_film import Film
from atelier_film_lab import PythonFilmLab
from atelier_pencil import PythonPencil
from narrow_loop import NarrowLoop
from polyglue_support import loop_keeper
from polyglue_support.data import PolyGlueData
from polyglue_support.error import PolyGlueError
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from polyglue_support.weak_ref import PolyGlueWeakRef

if sys.version_info >= (3, 13):
    import _interpreters
else:
    import _xxsubinterpreters as _interpreters


# An exception that cannot describe itself.
class SilentError(Exception):
    def __str__(self) -> str:
        raise RuntimeError("no text")


# An exception of the app whose status is not a PolyGlue status.
class HttpError(Exception):
    status = 1


# A courier whose generators and coroutines take their time or fail.
class SlowCourier(PythonCourier):
    def __init__(self, delay: float = 0, failure: Exception | None = None) -> None:
        self.delay = delay
        self.failure = failure
        self.closed = False

    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(self.delay)

        if self.failure is not None:
            raise self.failure

        return parcel

    async def members(self, crowd: Crowd) -> AsyncIterator[PolyGlueWeakRef[Darkroom]]:
        try:
            for member in crowd.members:
                await asyncio.sleep(self.delay)
                yield member

            if self.failure is not None:
                raise self.failure
        finally:
            self.closed = True

    # The second tool is not a tool, so the conversion fails after the first one was handed over.
    async def stock(self, shelf: Shelf) -> list[Tool]:
        LifecycleChecks.lost = weakref.ref(tool := PythonPencil())
        return [tool, "bad"]


# Takes its time to deliver. The collector runs meanwhile, so a call that nothing holds is lost.
class PatientCourier(PythonCourier):
    async def deliver(self, parcel: str) -> str:
        await asyncio.sleep(0.05)
        gc.collect()
        await asyncio.sleep(0.05)
        return await super().deliver(parcel)


class BadToolbox(Toolbox):
    def sort(self, tools: Sequence[Tool]) -> list[Tool]:
        LifecycleChecks.lost = weakref.ref(tool := PythonPencil())
        return [tool, "bad"]


class FailingGuest(Guest):
    def __init__(self, failure: Exception) -> None:
        self.failure = failure

    def heard(self, profile: Profile) -> int:
        raise self.failure


# Every call ends and every reference is released: when a task stops waiting, a loop closes, an exception has no text, a value is only half converted or foreign code waits for a Python thread.
class LifecycleChecks:
    # The last tool an implementation made for a result that failed to convert.
    lost: weakref.ref[Tool] | None = None

    @staticmethod
    def require(condition: bool, message: str) -> None:
        if not condition:
            raise AssertionError(f"The lifecycle check failed: {message}")

    @staticmethod
    def failure(action: Callable[[], object], message: str) -> PolyGlueError:
        try:
            action()
        except PolyGlueError as error:
            return error

        raise AssertionError(f"The lifecycle check failed: {message}: no PolyGlueError")

    @staticmethod
    def run() -> None:
        asyncio.run(LifecycleChecks.readers())
        asyncio.run(LifecycleChecks.failures())
        LifecycleChecks.closed_loops()
        LifecycleChecks.narrow_loop(loop_keeper.RENEWAL)
        LifecycleChecks.narrow_loop(0.02)
        LifecycleChecks.foreign_code()
        LifecycleChecks.films()
        LifecycleChecks.half_converted()
        LifecycleChecks.limits()
        LifecycleChecks.subinterpreter()
        print("Python lifecycle passed")

    @staticmethod
    def crowd(members: int) -> tuple[Darkroom, Crowd]:
        room = Darkroom.create()
        weak = PolyGlueWeakRef(room)
        return room, Crowd([weak] * members, {}, Success(weak))

    # A reader that stops waiting leaves the stream usable, one that closes the stream ends the other reader, and the generator stops as soon as its reader leaves.
    @staticmethod
    async def readers() -> None:
        gallery = Gallery.create()
        room, crowd = LifecycleChecks.crowd(2)
        stream = gallery.relay_members(SlowCourier(0.1), crowd)

        try:
            await asyncio.wait_for(anext(stream), 0.01)
        except TimeoutError:
            pass
        else:
            raise AssertionError("The lifecycle check failed: a slow item times out")

        member = await asyncio.wait_for(anext(stream), 10)
        LifecycleChecks.require(isinstance(member, PolyGlueWeakRef), "the next read continues with the item an earlier read gave up on")

        slow = SlowCourier(60)
        stream = gallery.relay_members(slow, crowd)
        reader = asyncio.create_task(LifecycleChecks.count(stream))
        await asyncio.sleep(0.05)

        try:
            await anext(stream)
        except PolyGlueError as error:
            LifecycleChecks.require(error.status is PolyGlueStatus.INVALID_STATE, "a second reader is refused")
        else:
            raise AssertionError("The lifecycle check failed: a second reader is refused")

        await stream.aclose()
        LifecycleChecks.require(await asyncio.wait_for(reader, 10) == 0, "closing a stream ends the task that reads it")
        deadline = time.monotonic() + 10

        while not slow.closed and time.monotonic() < deadline:
            await asyncio.sleep(0.001)

        LifecycleChecks.require(slow.closed, "a generator that waits for its own work closes when its reader leaves")
        room.release()

    @staticmethod
    async def count(stream: AsyncIterator[object]) -> int:
        return len([item async for item in stream])

    # Any exception ends the call. Only a PolyGlueError carries a status, text that is not valid Unicode arrives escaped, and an exception without text arrives as its class.
    @staticmethod
    async def failures() -> None:
        gallery = Gallery.create()
        room, crowd = LifecycleChecks.crowd(0)
        cases = [
            (FileNotFoundError("caf\udce9"), PolyGlueStatus.PROVIDER_FAILED, "caf\\udce9"),
            (SilentError(), PolyGlueStatus.PROVIDER_FAILED, "SilentError"),
            (HttpError("teapot"), PolyGlueStatus.PROVIDER_FAILED, "teapot"),
            (PolyGlueError(PolyGlueStatus.NOT_READY, "warming up"), PolyGlueStatus.PROVIDER_FAILED, "warming up"),
        ]

        for failure, status, message in cases:
            ServiceRegistry.set(Courier, SlowCourier(0, failure))

            for work in (ServiceRegistry.get(Courier).deliver("box"), LifecycleChecks.count(gallery.relay_members(SlowCourier(0, failure), crowd))):
                try:
                    await asyncio.wait_for(work, 10)
                except PolyGlueError as error:
                    LifecycleChecks.require(error.status is status and (error.message or None) == message, f"{type(failure).__name__} ends the call: got {error!r}")
                else:
                    raise AssertionError(f"The lifecycle check failed: {type(failure).__name__} ends the call")

        ServiceRegistry.clear(Courier)
        room.release()
        studio = Studio.create("Hello")
        profile = Profile("Ana", 1, None, Mood.CALM, Sharing.READ, b"", Point(1, 2), 1.0, 1.0, 1, 1, True)
        raised = LifecycleChecks.failure(lambda: studio.announce(FailingGuest(HttpError("teapot")), profile), "an exception of a synchronous implementation")
        LifecycleChecks.require(raised.status is PolyGlueStatus.PROVIDER_FAILED and raised.message == "teapot", "the status attribute of another exception is not a PolyGlue status")
        restored = pickle.loads(pickle.dumps(raised))
        LifecycleChecks.require(all(error.status is raised.status and error.message == "teapot" and str(error) == str(raised) for error in (restored, copy.copy(raised))), "a PolyGlueError survives pickling and copying")

    # A loop that closes before its work ends fails the native caller of a running coroutine and ends a stream whose pump never started.
    @staticmethod
    def closed_loops() -> None:
        loop = asyncio.new_event_loop()
        reported: list[str] = []
        caller = threading.Thread(target=lambda: reported.append(str(LifecycleChecks.failure(lambda: Studio.send("box"), "a call to a closed loop"))), daemon=True)

        async def called() -> None:
            ServiceRegistry.set(Courier, SlowCourier(60))
            caller.start()
            await asyncio.sleep(0.2)

        loop.run_until_complete(called())
        loop.close()
        gc.collect()
        caller.join(10)
        LifecycleChecks.require(not caller.is_alive() and "HOST_LOST" in reported[0], "a native caller ends when the loop of the coroutine closes")
        ServiceRegistry.clear(Courier)

        LifecycleChecks.closed_stream(True)
        LifecycleChecks.closed_stream(False)

    # The loop closes either after it started the pump or before it ever ran it.
    @staticmethod
    def closed_stream(started: bool) -> None:
        loop = asyncio.new_event_loop()
        gallery = Gallery.create()
        room, crowd = LifecycleChecks.crowd(1)

        async def opened() -> AsyncIterator[object]:
            ServiceRegistry.set(Courier, SlowCourier(60))
            stream = gallery.relay_members(ServiceRegistry.get(Courier), crowd)
            await asyncio.sleep(0.01)
            return stream

        stream = loop.run_until_complete(opened())

        if not started:
            stream = gallery.relay_members(ServiceRegistry.get(Courier), crowd)

        ServiceRegistry.clear(Courier)
        loop.close()
        gc.collect()

        try:
            asyncio.run(asyncio.wait_for(LifecycleChecks.count(stream), 10))
        except PolyGlueError as error:
            LifecycleChecks.require(error.status is PolyGlueStatus.HOST_LOST, "a stream whose loop closed ends with HOST_LOST")
        else:
            raise AssertionError("The lifecycle check failed: a stream whose loop closed ends")

        room.release()

    # A loop with short timers finishes every call, also one that lasts longer than the timer that holds it, and keeps none of them afterwards.
    @staticmethod
    def narrow_loop(renewal: float) -> None:
        usual = loop_keeper.RENEWAL
        loop_keeper.RENEWAL = renewal
        loop = NarrowLoop()

        async def called() -> weakref.ref[PatientCourier]:
            courier = PatientCourier()
            ServiceRegistry.set(Courier, courier)
            answers = await asyncio.gather(*(asyncio.to_thread(Studio.send, "box") for _ in range(4)))
            LifecycleChecks.require(len(set(answers)) == 1 and answers[0].startswith("box delivered,"), f"a loop with short timers finishes every call: got {answers}")
            ServiceRegistry.clear(Courier)
            return weakref.ref(courier)

        try:
            courier = loop.run_until_complete(called())
            gc.collect()
            LifecycleChecks.require(courier() is None, "a loop that keeps its cancelled timers keeps no finished call")
        finally:
            loop.run_until_complete(loop.shutdown_default_executor())
            loop.close()
            loop_keeper.RENEWAL = usual

    # A deleter and the stop of an async operation of C++ wait for another thread that calls Python, so releasing and cancelling give up the interpreter lock.
    @staticmethod
    def foreign_code() -> None:
        rings: list[int] = []

        def alarm(done: int, total: int) -> bool:
            rings.append(done)
            return True

        projector = Projector.create()
        photo = projector.rented(alarm)
        LifecycleChecks.require(photo.to_bytes() == bytes([5, 6]), "Python reads storage C++ rents")
        photo.release()
        LifecycleChecks.require(rings == [1], "releasing rented storage lets its deleter call Python from another thread")

        async def cancelled() -> None:
            guard = asyncio.create_task(projector.guard(alarm))
            await asyncio.sleep(0)
            guard.cancel()

            with contextlib.suppress(asyncio.CancelledError):
                await guard

        asyncio.run(cancelled())
        LifecycleChecks.require(rings == [1, 1], "cancelling a task lets the stop of the C++ operation call Python from another thread")

    # The adapter makes a new representation for each call, and C++ borrows its photo until the call ends.
    @staticmethod
    def films() -> None:
        projector = Projector.create()
        LifecycleChecks.require(projector.measure(Film(bytes([1, 2, 3]))) == 6, "C++ reads the film of an argument")
        LifecycleChecks.require(projector.splice([Film(bytes([1])), Film(bytes([2])), Film(bytes([3]))]) == 6, "C++ reads each film of a list")
        LifecycleChecks.require(projector.rewind(Reel("day", Film(bytes([7])), PythonPencil())).film == Film(bytes([7])), "a film crosses inside a record")

        async def shown() -> int:
            ServiceRegistry.set(FilmLab, PythonFilmLab())
            return await asyncio.to_thread(projector.screen, ServiceRegistry.get(FilmLab))

        LifecycleChecks.require(asyncio.run(shown()) == 10, "C++ reads the films of the reels a Python generator yields")
        ServiceRegistry.clear(FilmLab)

    # A value that fails to convert halfway releases the references it already took over.
    @staticmethod
    def half_converted() -> None:
        LifecycleChecks.failure(lambda: Studio.tidy(BadToolbox()), "a list with a wrong tool")
        LifecycleChecks.released("a synchronous implementation")

        async def stocked() -> None:
            ServiceRegistry.set(Courier, SlowCourier())

            try:
                await ServiceRegistry.get(Courier).stock(Shelf("a", PythonPencil(), None))
            except PolyGlueError:
                return
            finally:
                ServiceRegistry.clear(Courier)

        asyncio.run(stocked())
        LifecycleChecks.released("an async implementation")
        projector = Projector.create()

        def rewound() -> Reel:
            LifecycleChecks.lost = weakref.ref(tool := PythonPencil())
            return projector.rewind(Reel("blank", Film(bytes([0])), tool))

        async def rewound_later() -> Reel:
            LifecycleChecks.lost = weakref.ref(tool := PythonPencil())
            return await projector.rewind_later(Reel("blank", Film(bytes([0])), tool))

        for action, message in ((rewound, "a result"), (lambda: asyncio.run(rewound_later()), "an async result")):
            error = LifecycleChecks.failure(action, message)
            LifecycleChecks.require(error.status is PolyGlueStatus.CONVERSION_FAILED and error.message == "The film is blank", f"{message} keeps the status and message of its adapter")
            del error
            LifecycleChecks.released(message)

    @staticmethod
    def released(message: str) -> None:
        gc.collect()
        LifecycleChecks.require(LifecycleChecks.lost is not None and LifecycleChecks.lost() is None, f"{message} that fails to convert keeps no tool")

    # Numbers outside the native range fail with INVALID_ARGUMENT and never wrap around, and a text over the size limit fails with RESOURCE_EXHAUSTED.
    @staticmethod
    def limits() -> None:
        photo = PolyGlueData.copy(b"abcdef")
        studio = Studio.create("Hello")
        huge = 1 << 64
        actions = [lambda: photo.slice(huge, 3), lambda: photo.slice(0, huge), lambda: photo.slice(-1, 1), lambda: photo.write(b"Z", huge + 1), lambda: PolyGlueData.allocate(-1), lambda: PolyGlueData.allocate(huge), lambda: studio.describe(ShapeCircle(10**400))]

        for index, action in enumerate(actions):
            LifecycleChecks.require(LifecycleChecks.failure(action, f"limit {index}").status is PolyGlueStatus.INVALID_ARGUMENT, f"limit {index} is an invalid argument")

        oversized = LifecycleChecks.failure(lambda: studio.greet("x" * ((64 << 20) + 1)), "a text over the size limit")
        LifecycleChecks.require(oversized.status is PolyGlueStatus.RESOURCE_EXHAUSTED, "a text over the size limit exhausts the resources of a call")

        LifecycleChecks.require(photo.to_bytes() == b"abcdef", "a refused write changes nothing")

    # Native threads enter Python through the main interpreter, so a subinterpreter cannot open the binary.
    @staticmethod
    def subinterpreter() -> None:
        interpreter = _interpreters.create("legacy") if sys.version_info >= (3, 13) else _interpreters.create(isolated=False)
        code = f"import sys\nsys.path[:] = {sys.path!r}\nfrom polyglue_support.error import PolyGlueError\nfrom polyglue_support.native_binary import NativeBinary\ntry:\n    NativeBinary.open()\nexcept PolyGlueError as error:\n    assert 'main Python interpreter' in str(error), str(error)\nelse:\n    raise AssertionError('opened')"

        try:
            failure = _interpreters.run_string(interpreter, code)
        finally:
            _interpreters.destroy(interpreter)

        LifecycleChecks.require(failure is None, f"a subinterpreter fails to open the binary: {failure}")
