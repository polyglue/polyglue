import gc
import math
import sys

from atelier.api import Access, Listener, Mood, Point, Printer, Profile, ShapeCircle, ShapeEmpty, ShapeLabel, Store, Studio
from atelier_app import PythonPrinter
from framing.api import Frame
from polyglue_support.error import PolyGlueError
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus


class Check:
    @staticmethod
    def require(condition: bool, message: str) -> None:
        if not condition:
            raise AssertionError(message)

    @staticmethod
    def fails(status: PolyGlueStatus, action: object, message: str) -> None:
        try:
            action()
        except PolyGlueError as error:
            Check.require(error.status is status, f"{message}: got {error.status.name}")
            return

        raise AssertionError(f"{message}: no error")

    @staticmethod
    def rejects(action: object, message: str) -> None:
        try:
            action()
        except TypeError:
            return

        raise AssertionError(f"{message}: no TypeError")


# A Python listener that C++ calls back. It counts calls and can raise to report a failure.
class PythonListener(Listener):
    def __init__(self, failure: Exception | None = None) -> None:
        self.calls = 0
        self.failure = failure

    def heard(self, profile: Profile) -> int:
        self.calls += 1

        if self.failure is not None:
            raise self.failure

        return profile.age


# A Python store that replaces the C++ store in the shared slot, so a C++ static operation reaches it.
class PythonStore(Store):
    def __init__(self) -> None:
        self.amounts: dict[str, int] = {}

    def put(self, key: str, amount: int) -> None:
        self.amounts[key] = self.amounts.get(key, 0) + amount

    def find(self, key: str) -> int | None:
        return self.amounts.get(key)


class AtelierChecks:
    @staticmethod
    def profile(nickname: str | None) -> Profile:
        return Profile("Ana", 255, nickname, Mood.BUSY, Access.READ | Access.WRITE, b"\x00\xff\x10", Point(-3, 4), -0.0, 1.5, -(1 << 63), (1 << 64) - 1, True)

    @staticmethod
    def values(studio: Studio) -> None:
        Check.require(studio.greet("Ana") == "Hello, Ana", "C++ greets through the static factory")

        for nickname in (None, "Nina", "é"):
            profile = AtelierChecks.profile(nickname)
            echoed = studio.echo(profile)
            Check.require(echoed == profile, "A record round-trips exactly")
            Check.require(math.copysign(1.0, echoed.score) < 0, "A negative zero keeps its sign")

        Check.require(studio.describe(ShapeCircle(2.0)) == "circle 2.000000", "C++ reads the circle case")
        Check.require(studio.describe(ShapeLabel("tag")) == "label tag", "C++ reads the label case")
        Check.require(studio.describe(ShapeEmpty()) == "empty", "C++ reads the empty case")
        Check.require(studio.mirror(ShapeLabel("ab")) == ShapeLabel("abab"), "A variant comes back from C++")
        Check.require(studio.mirror(ShapeCircle(1.25)) == ShapeCircle(2.5), "A variant payload comes back from C++")
        Check.require(studio.mirror(ShapeEmpty()) == ShapeEmpty(), "A variant without payload comes back from C++")

    @staticmethod
    def rejections(studio: Studio) -> None:
        Check.rejects(lambda: studio.greet(7), "A wrong argument type is rejected")
        Check.rejects(lambda: studio.echo(Profile("Ana", True, None, Mood.BUSY, Access.READ, b"", Point(0, 0), 0.0, 0.0, 0, 0, True)), "A bool is not an integer")
        out_of_range = Profile("Ana", 256, None, Mood.CALM, Access.READ, b"", Point(0, 0), 0.0, 0.0, 0, 0, False)
        Check.fails(PolyGlueStatus.INVALID_ARGUMENT, lambda: studio.echo(out_of_range), "An integer out of range is rejected")
        inexact = Profile("Ana", 1, None, Mood.CALM, Access.READ, b"", Point(0, 0), 0.0, 0.1, 0, 0, False)
        Check.fails(PolyGlueStatus.PRECISION_LOSS, lambda: studio.echo(inexact), "A float32 is never rounded")
        Check.fails(PolyGlueStatus.INVALID_STATE, lambda: studio.fail(int(PolyGlueStatus.INVALID_STATE)), "A C++ failure keeps its status")

    @staticmethod
    def listeners(studio: Studio) -> None:
        listener = PythonListener()
        Check.require(studio.announce(listener, AtelierChecks.profile("x")) == 256, "C++ calls a Python listener and adds one")
        Check.require(listener.calls == 1, "The Python listener ran once")

        kept = studio.remember(listener)
        Check.require(kept.heard(AtelierChecks.profile(None)) == 255, "A listener C++ returns still reaches Python")
        Check.require(listener.calls == 2, "The returned listener is the Python implementation")

        failing = PythonListener(PolyGlueError(PolyGlueStatus.NOT_READY))
        Check.fails(PolyGlueStatus.NOT_READY, lambda: studio.announce(failing, AtelierChecks.profile(None)), "A Python failure keeps its status through C++")
        broken = PythonListener(ValueError("broken"))
        Check.fails(PolyGlueStatus.PROVIDER_FAILED, lambda: studio.announce(broken, AtelierChecks.profile(None)), "Any other Python exception is a provider failure")

    @staticmethod
    def services() -> None:
        ServiceRegistry.clear(Store)
        Check.require(not ServiceRegistry.contains(Store), "The store slot starts empty")

        # A slot reference reaches whatever the slot holds at each call, so a call made while it is empty reports a missing service.
        early = ServiceRegistry.get(Store)
        Check.fails(PolyGlueStatus.MISSING_SERVICE, lambda: early.find("tea"), "A call to an empty slot reports a missing service")

        # This check exercises the service slot itself, so it sets a C++ store there explicitly.
        ServiceRegistry.set(Store, Studio.store())
        store = ServiceRegistry.get(Store)
        store.put("tea", 2)
        store.put("tea", 3)
        Check.require(store.find("tea") == 5 and store.find("coffee") is None, "Python calls the C++ store in the slot")
        Check.require(Studio.total("tea") == 5, "C++ reads its own store from the slot")

        python_store = PythonStore()
        ServiceRegistry.set(Store, python_store)
        python_store.put("cake", 9)
        Check.require(Studio.total("cake") == 9 and Studio.total("pie") == -1, "C++ calls the Python store in the shared slot")
        Check.rejects(lambda: ServiceRegistry.set(Studio, Studio.create("No")), "Python cannot set a service only C++ implements")
        ServiceRegistry.clear(Store)
        Check.require(not ServiceRegistry.contains(Store), "Clearing empties the slot")

    # The IDL names the Python printer, so the first call from C++ creates it once, before any Python code touched its service.
    @staticmethod
    def created() -> None:
        Check.require(PythonPrinter.created == 0, "Nothing creates the printer before its first call")
        Check.require(Studio.printed("tea") == "[tea]", "C++ calls the Python printer it created on first use")
        Check.require(Studio.printed("cake") == "[cake]" and PythonPrinter.created == 1, "The printer is created once")
        Check.require(isinstance(ServiceRegistry.get(Printer), Printer) and ServiceRegistry.contains(Printer), "Python reaches the created printer through its slot")
        message = Studio.engraving()
        Check.require(message.startswith("Creating atelier_app.MissingEngraver for atelier.Engraver failed: AttributeError") and "MissingEngraver" in message, f"A failed creation names the missing class: {message}")

    # Python releases a C++ studio when it collects the last reference. release frees it at once, and a with block releases it when the block ends.
    @staticmethod
    def lifetimes() -> None:
        before = Studio.alive()
        collected = Studio.create("Gone")
        Check.require(Studio.alive() == before + 1, "C++ counts the new studio")
        del collected
        gc.collect()
        Check.require(Studio.alive() == before, "Collecting the last Python reference releases the C++ studio")

        released = Studio.create("Now")
        released.release()
        Check.require(Studio.alive() == before, "release frees the C++ studio at once")
        released.release()
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: released.greet("Ana"), "A call through a released reference reports a stale handle")

        with Studio.create("Scoped") as scoped:
            Check.require(scoped.greet("Ana") == "Scoped, Ana", "A studio works inside a with block")

        Check.require(Studio.alive() == before, "Leaving a with block releases the C++ studio")

    # The framing module compiles into the same app binary as atelier, so both reach C++ through one extension module.
    @staticmethod
    def modules() -> None:
        Check.require(Frame.area(3, 4) == 12, "A second module of the app binary calls C++")

    @staticmethod
    def run() -> None:
        studio = Studio.create("Hello")
        AtelierChecks.values(studio)
        AtelierChecks.rejections(studio)
        AtelierChecks.listeners(studio)
        AtelierChecks.lifetimes()
        AtelierChecks.services()
        AtelierChecks.created()
        AtelierChecks.modules()
        print(f"Python bindings passed on CPython {sys.version_info.major}.{sys.version_info.minor}")


if __name__ == "__main__":
    AtelierChecks.run()
