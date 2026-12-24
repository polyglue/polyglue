import asyncio
import dataclasses
import datetime
import gc
import math
import struct
import sys
import threading
import time
import types
import uuid
import weakref
from collections.abc import AsyncIterator, Sequence

from atelier.api import (
    DEFAULT_MOOD,
    FRAMES,
    LARGEST,
    MAX_CANVASES,
    NO_DISCOUNT,
    NO_SIZES,
    OPEN_ON_SUNDAY,
    SCALE,
    SIZES,
    STAMP,
    WELCOME,
    Agenda,
    Aisle,
    Booking,
    Brush,
    Cabinet,
    Courier,
    Crowd,
    Cupboard,
    Darkroom,
    Easel,
    Gallery,
    Grip,
    GripBlob,
    GripBoard,
    GripEmpty,
    GripHeld,
    Gripper,
    GripPick,
    GripRack,
    GripShelved,
    GripSpare,
    GripTiers,
    Guest,
    Inventory,
    Kettle,
    Kiln,
    Mood,
    Mount,
    Order,
    PagePoint,
    Pegboard,
    PlaqueCaptioned,
    PlaqueMany,
    PlaquePlain,
    PlaqueSpare,
    Point,
    PointPage,
    Postman,
    Potter,
    Printer,
    Profile,
    Proof,
    Rail,
    Reservation,
    Retoucher,
    Rigger,
    Ruler,
    SeatError,
    ShapeCircle,
    ShapeEmpty,
    ShapeLabel,
    Sharing,
    Shelf,
    Sighting,
    Steward,
    Store,
    Studio,
    TallyDataRef,
    TallyHanger,
    TallyListPoint,
    TallyOptionalPoint,
    TallyPoint,
    TeaKettle,
    Tool,
    Toolbox,
    Voucher,
)
from atelier_app import PythonPrinter
from atelier_courier import PythonCourier
from atelier_crate import PythonCrate
from atelier_palette import PythonPalette
from atelier_pencil import PythonPencil
from atelier_postman import PythonPostman
from atelier_potter import PythonPotter
from atelier_tea_kettle import PythonTeaKettle
from camera_checks import CameraChecks
from closed_caller_checks import ClosedCallerChecks
from framing.api import Frame, Hanger, Mat, Score, TallyInt32, Tone
from lifecycle_checks import LifecycleChecks
from polyglue_support.cancellation_source import CancellationSource
from polyglue_support.data import PolyGlueData
from polyglue_support.duration import PolyGlueDuration
from polyglue_support.error import PolyGlueError
from polyglue_support.failure import Failure
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from polyglue_support.timestamp import PolyGlueTimestamp
from polyglue_support.weak_ref import PolyGlueWeakRef
from polyglue_support.words import Words
from subscriptions_checks import SubscriptionsChecks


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


# A Python guest that C++ calls back. It counts calls and can raise to report a failure.
class PythonGuest(Guest):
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
        return Profile("Ana", 255, nickname, Mood.BUSY, Sharing.READ | Sharing.WRITE, b"\x00\xff\x10", Point(-3, 4), -0.0, 1.5, -(1 << 63), (1 << 64) - 1, True)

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
        Check.rejects(lambda: studio.echo(Profile("Ana", True, None, Mood.BUSY, Sharing.READ, b"", Point(0, 0), 0.0, 0.0, 0, 0, True)), "A bool is not an integer")
        out_of_range = Profile("Ana", 256, None, Mood.CALM, Sharing.READ, b"", Point(0, 0), 0.0, 0.0, 0, 0, False)
        Check.fails(PolyGlueStatus.INVALID_ARGUMENT, lambda: studio.echo(out_of_range), "An integer out of range is rejected")
        inexact = Profile("Ana", 1, None, Mood.CALM, Sharing.READ, b"", Point(0, 0), 0.0, 0.1, 0, 0, False)
        Check.fails(PolyGlueStatus.PRECISION_LOSS, lambda: studio.echo(inexact), "A float32 is never rounded")
        Check.fails(PolyGlueStatus.INVALID_STATE, lambda: studio.fail(int(PolyGlueStatus.INVALID_STATE)), "A C++ failure keeps its status")

    @staticmethod
    def guests(studio: Studio) -> None:
        guest = PythonGuest()
        Check.require(studio.announce(guest, AtelierChecks.profile("x")) == 256, "C++ calls a Python guest and adds one")
        Check.require(guest.calls == 1, "The Python guest ran once")

        kept = studio.remember(guest)
        Check.require(kept.heard(AtelierChecks.profile(None)) == 255, "A guest C++ returns still reaches Python")
        Check.require(guest.calls == 2, "The returned guest is the Python implementation")

        failing = PythonGuest(PolyGlueError(PolyGlueStatus.NOT_READY))
        Check.fails(PolyGlueStatus.NOT_READY, lambda: studio.announce(failing, AtelierChecks.profile(None)), "A Python failure keeps its status through C++")
        broken = PythonGuest(ValueError("broken"))
        Check.fails(PolyGlueStatus.PROVIDER_FAILED, lambda: studio.announce(broken, AtelierChecks.profile(None)), "Any other Python exception is a provider failure")

    @staticmethod
    def services() -> None:
        ServiceRegistry.clear(Store)
        Check.require(not ServiceRegistry.contains(Store), "The store slot starts empty")
        signals: list[None] = []
        observation = ServiceRegistry.observe(Store, lambda: signals.append(None))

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
        deadline = time.monotonic() + 10

        while not signals and time.monotonic() < deadline:
            time.sleep(0.01)

        Check.require(len(signals) >= 1, "Setting the slot signals its Python observer")
        observation.release()

        python_store = PythonStore()
        ServiceRegistry.set(Store, python_store)
        python_store.put("cake", 9)
        Check.require(Studio.total("cake") == 9 and Studio.total("pie") == -1, "C++ calls the Python store in the shared slot")
        ServiceRegistry.set(Studio, Studio.create("Slot "))
        Check.require(ServiceRegistry.get(Studio).greet("Ana") == "Slot , Ana", "Python stores a C++ studio in a slot only C++ implements")
        ServiceRegistry.clear(Studio)
        ServiceRegistry.clear(Store)
        Check.require(not ServiceRegistry.contains(Store), "Clearing empties the slot")

    # Closing detaches Python alone. The C++ store stays in its slot, and the next implementation attaches Python again.
    @staticmethod
    def detached() -> None:
        signals: list[None] = []
        observation = ServiceRegistry.observe(Store, lambda: signals.append(None))
        before = len(signals)
        ServiceRegistry.notify(Store)
        Check.require(len(signals) > before, "Notifying signals the observer")

        ServiceRegistry.set(Store, PythonStore())
        guest = PythonGuest(None)
        studio = Studio.create("Hi ")
        kept = studio.remember(guest)
        Check.fails(PolyGlueStatus.DRAIN_PENDING, lambda: ServiceRegistry.close(10), "Python cannot detach while native code holds its guest")
        Check.require(not ServiceRegistry.contains(Store), "Detaching clears the Python store")
        kept.release()
        studio.release()
        gc.collect()
        ServiceRegistry.close(10_000)
        observation.release()

        count = len(signals)
        ServiceRegistry.set(Store, Studio.store())
        ServiceRegistry.close(10_000)
        Check.require(ServiceRegistry.contains(Store) and len(signals) == count, "The C++ store stays, and the closed observation is silent")
        python_store = PythonStore()
        ServiceRegistry.set(Store, python_store)
        python_store.put("cake", 4)
        Check.require(Studio.total("cake") == 4, "The next implementation attaches Python again")
        ServiceRegistry.clear(Store)

    # The IDL names the Python printer, so the first call from C++ creates it once, before any Python code touched its service.
    @staticmethod
    def created() -> None:
        Check.require(PythonPrinter.created == 0, "Nothing creates the printer before its first call")
        Check.require(Studio.printed("tea") == "[tea]", "C++ calls the Python printer it created on first use")
        Check.require(Studio.printed("cake") == "[cake]" and PythonPrinter.created == 1, "The printer is created once")
        Check.require(isinstance(ServiceRegistry.get(Printer), Printer) and ServiceRegistry.contains(Printer), "Python reaches the created printer through its slot")
        Check.require(Studio.crafted() == "ruler", "A Python implementation names the tool a C++ function returns")
        Check.require(Studio.titled() == "No. 1,No. 2", "C++ calls the caption a Python implementation returns after the call")
        Check.require(Studio.captioned() == "pxy?axbxtxw!z!-", "C++ and a Python implementation exchange captions inside records, lists and results")
        Check.require(Studio.plaqued() == "vxt#mxnxk1k2", "C++ and a Python implementation exchange captions inside variants and maps")
        Check.require(Studio.surveyed() == "2,<x", "A Python implementation calls C++ callbacks that take and return Python functions")
        Check.require(Studio.recaptioned() == "a,[b]", "A Python implementation takes an absent and a present optional C++ caption")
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

    # Constants keep their exact values, and an order built from its defaults reaches C++ with them.
    @staticmethod
    def constants() -> None:
        Check.require(MAX_CANVASES == 12 and WELCOME == "Ol\u00e1, atelier" and SCALE == 1.5 and NO_DISCOUNT is None, "Scalar, text, float and optional constants keep their values")
        Check.require(LARGEST == 2**64 - 1 and STAMP == b"PG\xff" and DEFAULT_MOOD is Mood.BUSY and OPEN_ON_SUNDAY is False, "Integer extremes, bytes, enum and bool constants keep their values")
        Check.require(SIZES == (30, 40, 60) and FRAMES == ("oak",) and NO_SIZES == (), "List and array constants are tuples")
        Check.require(Studio.summarize(Order(canvas="sea")) == "sea x1 calm none", "Defaults fill the fields a caller leaves out")
        Check.require(Studio.summarize(Order(canvas="sky", note="framed", count=MAX_CANVASES)) == "sky x12 calm framed", "Keyword arguments replace defaults in any order")
        Check.rejects(lambda: Order("sea"), "A record with defaults takes its fields by keyword")

    # Every collection kind crosses from Python to C++, into the Python printer and back. Lists come back as tuples, sets as frozensets and maps as read-only mappings, and a wrong shape fails before it crosses.
    @staticmethod
    def collections() -> None:
        inventory = Inventory(samples=[1, -2], switches=(True, False), weights=[1.5], moods=[Mood.CALM], labels=["olá"], blobs=[b"\x00\x01"], points=[Point(1, 2)], marks=None, tags={"oak"}, stock={"oak": 2}, shelves=[["a"], []])
        stocked = Studio.restock(inventory)
        Check.require(stocked.samples == (1, -2, 1, 7) and stocked.switches == (True, False, True) and stocked.weights == (1.5, 0.5), "Scalar arrays keep their elements in order")
        Check.require(stocked.moods == (Mood.CALM, Mood.BUSY) and stocked.labels == ("olá", "py", "cpp") and stocked.blobs == (b"\x00\x01", b"\x00\xff"), "Lists of enums, text and bytes cross both ways")
        Check.require(stocked.points == (Point(1, 2), Point(3, -4)) and stocked.marks == (-1,) and stocked.shelves == (("a",), (), ("top", "bottom")), "Lists of records, optional lists and nested lists cross both ways")
        Check.require(stocked.tags == frozenset({"oak", "py", "cpp"}) and isinstance(stocked.tags, frozenset), "A set comes back as a frozenset")
        Check.require(dict(stocked.stock) == {"oak": 2, "py": 2, "cpp": 1} and isinstance(stocked.stock, types.MappingProxyType), "A map comes back as a read-only mapping")

        empty = Studio.restock(dataclasses.replace(inventory, samples=(), switches=(), weights=(), moods=(), labels=(), blobs=(), points=(), marks=(5,), tags=frozenset(), stock={}, shelves=()))
        Check.require(empty.samples == (0, 7) and empty.marks is None and empty.tags == frozenset({"py", "cpp"}), "Empty collections cross")
        Check.rejects(lambda: Studio.restock(dataclasses.replace(inventory, labels="oak")), "A string is not a list of strings")
        Check.rejects(lambda: Studio.restock(dataclasses.replace(inventory, tags=["oak"])), "A list is not a set")
        Check.fails(PolyGlueStatus.INVALID_ARGUMENT, lambda: Studio.restock(dataclasses.replace(inventory, samples=[1 << 31])), "An array element out of range fails")
        Check.fails(PolyGlueStatus.PRECISION_LOSS, lambda: Studio.restock(dataclasses.replace(inventory, weights=[0.1])), "An inexact float32 element fails")

        # Native code never sends a malformed list, so the guards of the decoders are checked on bytes built here.
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.decode_array(b"\x01\x02\x03", "i"), "A partial array element is rejected")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.unpack(struct.pack("<2Q", 1, 9)), "A text list element past the end is rejected")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.unpack_records(struct.pack("<2Q", 2, 0), 1, (), lambda words, values: words[0]), "A record list count past the end is rejected")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.unpack_records(struct.pack("<3Q", 1, 0, 9), 1, (0,), lambda words, values: values[0]), "A byte slot past the end is rejected")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.distinct_set(["oak", "oak"]), "A repeated set key is rejected")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Words.distinct_map([("oak", 1), ("oak", 2)]), "A repeated map key is rejected")

    # A business result is a Success or Failure value in arguments, results, record fields, list elements and optionals, and it crosses through a Python implementation too.
    @staticmethod
    def results() -> None:
        Check.require(Studio.reserve(4) == Success("4 seats") and Studio.reserve(11) == Failure(SeatError.FULL) and Studio.reserve(0) == Failure(SeatError.CLOSED), "Both branches return from a Python implementation through C++")
        Check.require(Studio.settle(Success(None)) == "settled" and Studio.settle(Failure("card declined")) == "failed: card declined", "A void success and a failure cross as arguments")

        reviewed = Studio.review(Reservation(outcome=Success("window"), history=[Failure("early")], pending=None))
        Check.require(reviewed.outcome == Failure(SeatError.FULL) and reviewed.history == (Failure("early"), Success(1), Failure("late")) and reviewed.pending == Failure(SeatError.CLOSED), "Results cross inside records, lists and optionals")
        Check.require(Studio.review(reviewed).outcome == Success("retry") and Studio.review(reviewed).pending is None, "A failure field and a present optional result cross back")

        match Studio.reserve(2):
            case Success(value):
                Check.require(value == "2 seats", "A Success matches by its value")
            case Failure(error):
                raise AssertionError(f"Unexpected failure {error}")

        Check.rejects(lambda: Studio.settle("settled"), "A plain value is not a Result")

    # A generic record instance is a dataclass named after its type arguments, and its specialize name is the same class.
    @staticmethod
    def generics() -> None:
        page = Studio.plot(3)
        Check.require(PointPage is PagePoint and isinstance(page, PointPage) and page == PointPage(items=(Point(0, 0), Point(1, 1), Point(2, 2)), total=30), "The specialize name is the instance class")
        Check.require(Studio.measure(PointPage(items=[Point(1, 2)], total=4)) == 7, "A generic instance crosses from Python")

    # A derived interface subclasses its base. A received reference is the most derived interface its provider advertises, and a Python brush passed or stored as a tool keeps its brush view.
    @staticmethod
    def inheritance() -> None:
        ruler = Studio.ruler()
        Check.require(isinstance(ruler, Ruler) and ruler.name() == "ruler" and ruler.length() == 30, "A C++ ruler returned as a tool is a Ruler")
        brush = Studio.brush()
        Check.require(isinstance(brush, Brush) and isinstance(brush, Tool) and brush.name() == "sable" and brush.paint("dot") == "sable dot", "A C++ brush answers its own and its inherited operations")
        Check.require(Studio.use(brush) == "sable wave" and Studio.use(ruler) == "ruler", "A received reference passed back as a tool keeps its provider")

        class PythonBrush(Brush):
            def name(self) -> str:
                return "python"

            def formal_name(self, formal: bool) -> str:
                return "fine python" if formal else self.name()

            def paint(self, stroke: str) -> str:
                return f"python {stroke}"

        class PythonTool(Tool):
            def name(self) -> str:
                return "pencil"

        Check.require(Studio.use(PythonBrush()) == "python wave" and Studio.use(PythonTool()) == "pencil", "A Python brush passed as a tool casts down in C++")
        Check.require(brush.formal_name(True) == "fine sable" and Studio.title(brush) == "fine sable" and Studio.title(PythonBrush()) == "fine python", "An overload of an inherited operation crosses both ways under its Python name")
        stocked = Studio.stock(Shelf(label="top", tool=ruler, spare=PythonBrush()))
        Check.require(stocked.label == "top:ruler" and isinstance(stocked.tool, Brush) and stocked.tool.paint("dot") == "python dot" and stocked.spare is None, "A Python brush lent inside a record comes back inside another and outlives the call")
        Check.require(Studio.pick(None) is None and Studio.pick(PythonTool()).name() == "pencil", "Optional references cross both ways")
        held = Studio.grip(True)
        Check.require(isinstance(held, GripHeld) and isinstance(held.value, Ruler) and isinstance(Studio.grip(False), GripEmpty), "A variant case holds a reference")
        shelved = Studio.regrip(GripHeld(value=PythonTool()))
        Check.require(isinstance(shelved, GripShelved) and shelved.value.label == "cpp" and shelved.value.tool.name() == "pencil", "A variant case holds a record with a Python reference")
        regripped = Studio.regrip(shelved)
        made = Studio.regrip(GripEmpty())
        Check.require(isinstance(regripped, GripHeld) and regripped.value.name() == "pencil" and isinstance(made, GripHeld) and made.value.name() == "ruler", "Variant cases with references cross both ways")

        spare = Studio.regrip(GripRack(value=[ruler, PythonTool()]))
        rack = Studio.regrip(spare)
        Check.require(isinstance(spare, GripSpare) and spare.value is not None and spare.value.name() == "pencil" and isinstance(rack, GripRack) and [tool.name() for tool in rack.value] == ["pencil", "ruler"], "Variant cases with an optional and a list of references cross both ways")
        lone = Studio.regrip(GripSpare(value=None))
        Check.require(isinstance(lone, GripRack) and [tool.name() for tool in lone.value] == ["ruler"] and Studio.regrip(GripRack(value=[])) == GripSpare(value=None), "Empty optional and list cases cross")
        tiers = Studio.regrip(GripBoard(value={"front": ruler}))
        board = Studio.regrip(GripTiers(value=[[ruler], [PythonTool()]]))
        Check.require(isinstance(tiers, GripTiers) and tiers.value[0][0].name() == "ruler" and isinstance(board, GripBoard) and {key: tool.name() for key, tool in board.value.items()} == {"0": "ruler", "1": "pencil"}, "Variant cases with a map and nested lists of references cross both ways")
        picked = Studio.regrip(GripPick(value=Success(ruler)))
        refused = Studio.regrip(GripPick(value=Failure("late")))
        Check.require(isinstance(picked, GripPick) and isinstance(picked.value, Success) and picked.value.value.name() == "ruler" and refused == GripPick(value=Failure("late in C++")), "Variant cases with a result cross both ways")
        blob = Studio.regrip(GripBlob(value=PolyGlueData.copy(bytes([5, 6]))))
        Check.require(isinstance(blob, GripBlob) and blob.value.to_bytes() == bytes([5, 6]), "Variant cases with a DataRef cross both ways")

        class PythonGripper(Gripper):
            def flip(self, grip: Grip) -> Grip:
                return GripShelved(value=Shelf(label="python", tool=grip.value, spare=None)) if isinstance(grip, GripHeld) else GripEmpty()

        Check.require(Studio.flip_with(PythonGripper()) == "python:ruler", "A Python implementation receives and returns variant cases with references")
        drawn = Studio.draw(True)
        Check.require(isinstance(drawn, Success) and drawn.value.name() == "ruler" and Studio.draw(False) == Failure(SeatError.CLOSED), "A Result holds a reference")
        Check.require(Studio.arrange() == "oak ruler,pencil,sable blue", "A Python implementation reads a borrowed reference in a record and hands references over in its result")

        racked = Studio.rack([PythonTool(), ruler, PythonBrush()])
        Check.require(isinstance(racked, tuple) and [tool.name() for tool in racked] == ["python", "ruler", "pencil", "ruler"] and isinstance(racked[0], Brush) and isinstance(racked[3], Ruler), "A list of references crosses both ways and keeps each provider")
        Check.require(len(Studio.rack([])) == 1, "An empty list of references crosses")
        pencil = PythonTool()
        watched = weakref.ref(pencil)
        racked = Studio.rack([pencil])
        del pencil, racked
        gc.collect()
        Check.require(watched() is None, "Native code releases the Python references of a list it received and returned")
        Check.rejects(lambda: Studio.rack([PythonTool(), "pencil"]), "Every element of a list of references is checked")

        class PythonToolbox(Toolbox):
            def sort(self, tools: Sequence[Tool]) -> Sequence[Tool]:
                return (*sorted(tools, key=lambda tool: tool.name()), PythonTool())

        made: list[weakref.ref[Tool]] = []

        class WatchedToolbox(Toolbox):
            def sort(self, tools: Sequence[Tool]) -> Sequence[Tool]:
                tool = PythonTool()
                made.append(weakref.ref(tool))
                return (tool,)

        Check.require(Studio.tidy(PythonToolbox()) == "ruler,sable,pencil", "A Python implementation receives a list of references and returns references it made")
        Check.require(Studio.tidy(WatchedToolbox()) == "pencil", "A Python implementation returns a list with one reference")
        gc.collect()
        Check.require(made[0]() is None, "C++ releases the references a Python implementation transferred in its list")

        def names(tools: Sequence[Tool]) -> list[str]:
            return [tool.name() for tool in tools]

        cabinet = Studio.shelve(Cabinet(tools=[PythonTool(), ruler], spare=None, picked=Failure(SeatError.CLOSED)))
        picked = cabinet.picked
        Check.require(names(cabinet.tools) == ["ruler", "pencil"] and cabinet.spare is not None and names(cabinet.spare) == ["pencil", "ruler"] and isinstance(picked, Success) and names(picked.value) == ["pencil"], "Lists of references cross inside a record, an optional and a result")
        emptied = Studio.shelve(Cabinet(tools=[], spare=[ruler], picked=Success([ruler])))
        Check.require(emptied.tools == () and emptied.spare is None and emptied.picked == Failure(SeatError.FULL), "An empty cabinet is full and keeps no spares")

        class PythonCupboard(Cupboard):
            def fill(self, cabinet: Cabinet) -> Cabinet:
                return Cabinet(tools=(PythonTool(), *cabinet.tools), spare=cabinet.tools, picked=Success(tuple(reversed(cabinet.tools))))

        racks = Studio.shelves([Shelf(label="a", tool=PythonTool(), spare=PythonBrush()), Shelf(label="b", tool=ruler, spare=None)])
        Check.require([shelf.label for shelf in racks] == ["b", "a", "cpp"] and names([shelf.tool for shelf in racks]) == ["ruler", "pencil", "ruler"], "A list of records with references crosses both ways")
        Check.require(racks[1].spare is not None and racks[1].spare.paint("dot") == "python dot" and racks[2].spare is not None and racks[2].spare.paint("dot") == "sable dot", "Optional references inside a list of records keep their providers")
        aisle = Studio.aisle(Aisle(shelves=racks, spare=None))
        Check.require([shelf.label for shelf in aisle.shelves] == ["cpp", "a", "b"] and aisle.spare is not None and [shelf.label for shelf in aisle.spare] == ["b", "a", "cpp"], "A list of records with references crosses inside a record and an optional")

        class PythonSteward(Steward):
            def arrange(self, aisle: Aisle) -> Aisle:
                return Aisle(shelves=(Shelf(label="py", tool=PythonTool(), spare=PythonBrush()), *aisle.shelves), spare=aisle.shelves)

        Check.require(Studio.tend(PythonSteward()) == "py:pencil+python dot,top:ruler|top:ruler", "A Python implementation receives records with references in a list and returns them with its own")
        pegs = Studio.pegs({"top": PythonTool(), "low": ruler})
        Check.require(sorted(pegs) == ["low", "spare", "top"] and pegs["top"].name() == "pencil" and pegs["spare"].name() == "ruler", "A map with Python and C++ tools crosses both ways")

        class PythonRigger(Rigger):
            def hang(self, board: Pegboard) -> Pegboard:
                return Pegboard(pegs={**board.pegs, "right": PythonTool()})

        Check.require(Studio.mount(PythonRigger()) == "left:ruler,right:pencil", "A Python implementation receives a map of C++ tools and returns it with its own")
        Check.require(Studio.stack(PythonCupboard()) == "pencil,ruler,sable|ruler,sable|sable,ruler", "A Python implementation receives lists of references inside a record and returns them, even twice, with its own")

        ServiceRegistry.set(Tool, PythonBrush())
        Check.require(Studio.use_service() == "python wave", "A Python brush stored in the tool slot casts down in C++")
        ServiceRegistry.clear(Tool)

    # A Python function passed as a callback is called within its lifetime: a scoped one during the call, a retained one later and a one-shot one once. A Python implementation calls the C++ functions it receives the same way.
    @staticmethod
    def callbacks() -> None:
        easel = Easel.create()
        seen: list[int] = []
        Check.require(easel.render(5, lambda done, total: seen.append(done) is None and done < 3) == 2 and seen == [1, 2, 3], "A scoped Python function runs during the call and can stop it")
        Check.require(easel.render(3, lambda done, total: easel.render(2, lambda inner, count: True) == 2) == 3, "A Python function calls C++ again with a function of its own")
        easel.keep(lambda done, total: done == 7)
        Check.require(easel.fire(7) and not easel.fire(1), "A retained Python function stays callable after its call")
        Check.require(easel.once(lambda title: title.upper(), "sea") == "SEA", "A one-shot Python function runs once")
        easel.escape(lambda done, total: True)
        Check.require(easel.late() == PolyGlueStatus.STALE_HANDLE, "A scoped function kept past its call is stale")
        Check.rejects(lambda: easel.render(1, 42), "A value that is not callable is not a callback")
        kept: list[Tool] = []

        def borrow(tool: Tool) -> str:
            kept.append(tool)
            return tool.name()

        Check.require(easel.lend(borrow) == "ruler", "A Python function reads the C++ tool it receives during the call")
        Check.require(kept[0].name() == "ruler", "A Python function keeps a tool it received after the call")
        Check.require(easel.forge(lambda name: PythonPencil()) == "pencil", "C++ names the Python tool a Python function returns")
        Check.require(easel.survey(4, lambda count, progress: sum(1 for done in range(1, count + 1) if progress(done, count))) == 3, "A Python function receives a C++ progress callback and calls it")
        Check.require(easel.brand(lambda prefix: lambda title: prefix + title) == "#a#b", "C++ calls the caption a Python function returns")
        Check.require(easel.hang(Mount("python", lambda title: title + "!", None)) == "a!" and easel.rehang("z") == "z!", "C++ keeps a Python caption inside a mount after the call")
        mount = easel.mount("#")
        Check.require(mount.caption("x") == "#x" and mount.spare is not None and mount.spare("y") == "y?", "Python calls the C++ captions inside a returned mount")
        Check.require(easel.tally([lambda title: "1" + title, lambda title: "2" + title]) == "1x2x", "C++ calls a list of Python captions")
        captions = easel.captions(["a", "b"])
        Check.require([caption("x") for caption in captions] == ["ax", "bx"], "Python calls a returned list of C++ captions")
        attempted = easel.attempt("t")
        Check.require(isinstance(attempted, Success) and attempted.value("x") == "tx" and isinstance(easel.attempt(""), Failure), "Python calls a C++ caption inside a result")
        Check.require(easel.maybe(3, None) == -1 and easel.maybe(3, lambda done, total: done != 2) == 2, "Python passes an absent and a present optional progress callback")
        Check.require(easel.plaque(PlaquePlain("p")) == "p" and easel.plaque(PlaqueSpare(None)) == "-" and easel.plaque(PlaqueMany([lambda title: "1" + title, lambda title: "2" + title])) == "1x2x", "C++ reads Python captions in variant cases")
        Check.require(easel.plaque(PlaqueCaptioned(lambda title: title + "!")) == "a!" and easel.replaque("z") == "z!", "C++ keeps a Python caption inside a variant after the call")
        plaque_of = easel.plaque_of("#")
        Check.require(isinstance(plaque_of, PlaqueCaptioned) and plaque_of.value("x") == "#x", "Python calls the C++ caption inside a returned variant")
        Check.require(easel.board({"b": lambda title: title + "2", "a": lambda title: title + "1"}) == "a1b2", "C++ calls a map of Python captions")
        boards = easel.boards(["m", "n"])
        Check.require(len(boards) == 2 and boards["m"]("x") == "mx" and boards["n"]("x") == "nx", "Python calls a returned map of C++ captions")
        pace = easel.pacer(2)
        Check.require(pace(1, 3) and not pace(2, 3), "Python calls the progress callback C++ returns after the call")
        Check.fails(PolyGlueStatus.PROVIDER_FAILED, lambda: easel.render(1, lambda done, total: 1 / 0), "An exception in a callback fails the call")

        Check.require(Studio.framed("sea") == "<sea>", "A Python implementation calls a scoped C++ function")
        followed = PythonPrinter.followed
        escaped = PythonPrinter.escaped
        Check.require(followed is not None and followed(4, 4) and not followed(1, 4), "A Python implementation keeps a retained C++ function")
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: escaped("late"), "A scoped C++ function kept past its call is stale")
        PythonPrinter.followed = None
        PythonPrinter.escaped = None

    # A Python source cancels C++ work cooperatively, and a Python implementation observes a C++ token, retaining it to observe after the call.
    @staticmethod
    def cancellation() -> None:
        easel = Easel.create()
        idle = CancellationSource()
        Check.require(easel.paint(5, idle.token(), lambda done, total: True) == 5, "An uncancelled token lets the work finish")

        source = CancellationSource()
        token = source.token()
        Check.require(easel.paint(9, token, lambda done, total: done != 3 or source.cancel() is not None) == 3 and token.is_cancelled, "A Python source cancelled from a callback stops the C++ loop")
        source.cancel()
        source.release()
        Check.require(token.is_cancelled, "A token keeps observing after its source is released")
        painted: list[int] = []
        Check.fails(PolyGlueStatus.CANCELLED, lambda: easel.paint(2, token, lambda done, total: painted.append(done) is None), "A cancelled token stops a call")
        Check.require(not painted, "A call with a cancelled token never enters C++")
        token.release()
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: token.is_cancelled, "A released token is stale")
        Check.rejects(lambda: easel.paint(1, None, lambda done, total: True), "A token is required")

        Check.require(Studio.counted(4, False) == 4 and PythonPrinter.observed is not None and not PythonPrinter.observed.is_cancelled, "A Python implementation observes a C++ token")
        Check.require(Studio.counted(4, True) == 4 and PythonPrinter.observed.is_cancelled, "A retained token observes cancellation after the call")
        PythonPrinter.observed = None

    # Python awaits C++ async operations on its event loop. A cancelled task ends the await at once, and a cancelled declared token also reaches the C++ work.
    @staticmethod
    def asynchronous() -> None:
        asyncio.run(AtelierChecks.awaited(Gallery.create()))
        asyncio.run(AtelierChecks.implemented())
        asyncio.run(AtelierChecks.weakly_awaited(Gallery.create()))
        asyncio.run(AtelierChecks.streamed())
        asyncio.run(AtelierChecks.produced())
        early = Studio.mail("early")
        Check.require(early.startswith(f"{PolyGlueStatus.NOT_READY.value} "), "A named implementation with async operations is not created by a thread without an event loop, and a later call may create it")
        asyncio.run(AtelierChecks.posted())
        asyncio.run(AtelierChecks.inherited())
        Check.fails(PolyGlueStatus.INVALID_STATE, lambda: ServiceRegistry.set(Courier, PythonCourier()), "An implementation with async operations is set inside a running event loop")

    # Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived Python implementation keeps its view when it crosses or is stored as a base.
    @staticmethod
    async def inherited() -> None:
        kettle = Studio.tea_kettle()
        Check.require(await kettle.boil(5) == 10 and await kettle.whistle() == "on" and kettle.spouts() == 3, "A C++ tea kettle runs its own and its inherited async operations")
        received = Studio.kettle()
        Check.require(isinstance(received, TeaKettle) and isinstance(received, Kettle) and received.spouts() == 3, "A C++ tea kettle returned as a kettle is a TeaKettle")
        Check.require(Studio.is_tea_kettle(PythonTeaKettle()), "A Python tea kettle passed as a kettle binds as a tea kettle")

        mats = (Mat(width=4, tone=Tone.BLACK), Mat(width=2, tone=Tone.IVORY))
        crate = Studio.keep(PythonCrate(mats))
        Check.require(crate.label() == "fragile" and crate.stock(None) == mats and crate.stock(mats[1]) == mats[1:], "Inherited operations carry an optional mat and a list of the framing module")
        Check.require(crate.named({"a": mats[0]}) == Success(mats[:1]) and crate.named({}) == Failure("empty"), "An inherited operation carries a map and a result of the framing module")
        Check.require([mat async for mat in crate.deliveries()] == list(mats), "An inherited operation returns a stream of the framing module")

        ServiceRegistry.set(Kettle, PythonTeaKettle())
        Check.require(Studio.kettle_spouts() == 2, "C++ casts the Python tea kettle stored as a kettle")
        Check.require(await ServiceRegistry.get(Kettle).boil(4) == 12, "The boiling a Python tea kettle inherits reaches it through the kettle slot")
        ServiceRegistry.clear(Kettle)

        Check.require(Studio.is_palette(PythonPalette()), "A Python palette passed as a tool binds as a palette")
        ServiceRegistry.set(Tool, PythonPalette())
        Check.require(Studio.is_palette(ServiceRegistry.get(Tool)), "A Python palette stored as a tool keeps its palette view")
        ServiceRegistry.clear(Tool)

    # The first call through the empty postman slot creates the named Python class and binds it to the event loop of the calling thread, which then runs its coroutines.
    @staticmethod
    async def posted() -> None:
        Check.require(await ServiceRegistry.get(Postman).post("note") == "note posted", "The first call from the event loop thread creates the named implementation")
        Check.require(await asyncio.to_thread(Studio.mail, "card") == "card posted", "C++ awaits the coroutines of a named Python implementation from another thread")
        forwarded = Studio.forward(PythonPostman())
        Check.require(await forwarded.post("memo") == "memo posted", "A Python implementation with async operations returns from C++ bound to the running loop")
        Check.require(await asyncio.to_thread(Studio.mail_with, forwarded, "parcel") == "parcel posted", "C++ awaits a Python implementation passed as a reference from another thread")

    @staticmethod
    async def awaited(gallery: Gallery) -> None:
        Check.require(await gallery.price("Dawn") == 400, "An async result completed at once reaches the coroutine")
        developed = await gallery.develop(PolyGlueData.copy(bytes([1, 2, 3])))
        Check.require(developed.to_bytes() == bytes([2, 3]), "An async C++ operation takes and returns a DataRef")
        strokes: list[int] = []

        def stroke(done: int, total: int) -> bool:
            strokes.append(done)
            return done < 3

        Check.require(await gallery.sketch(4, stroke) == 2 and strokes == [1, 2, 3], "C++ calls a Python callback from a worker thread until an async sketch completes")
        pacing = await gallery.pacing(2)
        Check.require(pacing(1, 3) and not pacing(2, 3), "Python owns the progress callback an async C++ operation completes with")
        Check.require(await gallery.frame(lambda title: f"<{title}>", "dusk") == "<dusk>", "C++ calls a one-shot Python caption once from a worker thread")
        Check.require(await gallery.probe(3, None) == -1 and await gallery.probe(3, lambda done, total: done != 2) == 1, "An async C++ operation calls an optional Python callback from a worker thread")

        async def spinner(count: int) -> AsyncIterator[int]:
            for piece in range(1, count + 1):
                await asyncio.sleep(0)
                yield piece * 10

        Check.require(await gallery.spin(3, spinner) == 60, "C++ reads the stream a Python async generator function returns, which runs on the event loop that passed it")
        Check.require(await gallery.stack(Mount(name="python", caption=lambda title: title + "!", spare=None)) == "a!" and gallery.restack("z") == "z!", "C++ keeps a Python caption inside a mount an async operation passed")
        album = await gallery.album(Proof(photo=PolyGlueData.copy(bytes([4, 5, 6])), caption="noon"))
        Check.require(len(album) == 2 and album[1].caption == "noon copy" and [proof.photo.to_bytes() for proof in album] == [bytes([4, 5, 6]), bytes([5, 6])], "An async C++ operation takes and returns DataRef values inside records and lists")
        shelf = await gallery.rack([Shelf(label="a", tool=PythonPencil(), spare=None), Shelf(label="b", tool=await gallery.lend("Dusk"), spare=PythonPencil())])
        Check.require(shelf is not None and shelf.label == "b" and shelf.tool.name() == "ruler" and shelf.spare is not None and shelf.spare.paint("x") == "pencil x" and await gallery.rack([]) is None, "Tools cross inside the list and optional of an async operation")
        tool = await gallery.lend("Dawn")
        Check.require(isinstance(tool, Ruler) and tool.length() == 30, "An async interface result becomes the most derived proxy")

        try:
            await gallery.refuse(7)
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.INVALID_ARGUMENT and error.message == "No painting has code 7", "An async failure keeps its status and message")
        else:
            raise AssertionError("A failed async operation raises PolyGlueError")

        source = CancellationSource()
        token = source.token()
        held = asyncio.create_task(gallery.hold(token))
        await asyncio.sleep(0)
        Check.require(not held.done() and gallery.resume("sold"), "C++ holds the request until a later call")
        Check.require(await held == "sold", "A request completed by a later call resumes the coroutine")

        held = asyncio.create_task(gallery.hold(token))
        await asyncio.sleep(0)
        held.cancel()

        try:
            await held
        except asyncio.CancelledError:
            pass
        else:
            raise AssertionError("A cancelled task raises CancelledError")

        Check.require(not gallery.cancelled() and gallery.resume("late"), "Caller cancellation leaves the C++ work running, and completing it later is harmless")

        held = asyncio.create_task(gallery.hold(token))
        await asyncio.sleep(0)
        source.cancel()
        Check.require(gallery.cancelled(), "A cancelled declared token cancels the C++ operation")

        try:
            await held
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.CANCELLED, "A request cancelled by its token fails with CANCELLED")
        else:
            raise AssertionError("A request cancelled by its token raises PolyGlueError")

        # The event loop of a thread ends while C++ still holds a request it started.
        ended = threading.Thread(target=lambda: asyncio.run(AtelierChecks.leave_request(gallery)))
        ended.start()
        await asyncio.to_thread(ended.join)
        Check.require(gallery.resume("late"), "C++ completes a request whose thread and event loop ended")

        try:
            await gallery.hold(token)
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.CANCELLED and not gallery.resume("never"), "A request whose token is already cancelled never enters C++")
        else:
            raise AssertionError("A request whose token is already cancelled raises PolyGlueError")

        token.release()
        source.release()

    # C++ and Python await a Python implementation whose coroutines run on the loop that set it. C++ waits on worker threads, so the loop stays free to run them.
    @staticmethod
    async def implemented() -> None:
        ServiceRegistry.set(Courier, PythonCourier())
        Check.require(await asyncio.to_thread(Studio.send, "box") == "box delivered,pencil,ruler,pencil", "C++ awaits Python coroutines, including one that hands over a Python implementation and one that takes a shelf and returns tools")
        Check.require(await asyncio.to_thread(Studio.tracked) == "1:12", "A Python implementation calls the C++ callback of an async operation from its coroutine")
        Check.require(await asyncio.to_thread(Studio.awaited) == "pacing,lineup,<dawn>,-1,2", "C++ owns the Python callbacks async Python operations complete with and lends them one-shot and optional C++ callbacks")
        Check.require(await asyncio.to_thread(Studio.mounted) == "dusk mounted:89" and [photo.to_bytes() for photo in PythonCourier.mounted] == [bytes([7]), bytes([8, 9])], "An async Python implementation receives DataRef values inside records and lists and returns one inside an optional record")
        # A PolyGlueData is writable only while it is the sole owner of its bytes, so the write proves the glue released the owner the courier transferred inside its result.
        fresh_print = PythonCourier.fresh_print
        Check.require(fresh_print is not None, "The Python courier returned a new photo")
        fresh_print.write(bytes([1, 2]))
        Check.require(fresh_print.to_bytes() == bytes([1, 2]), "The glue keeps no owner of a DataRef an async Python implementation returns inside a record")
        Check.require(await asyncio.to_thread(Studio.developed) == "67" and PythonCourier.developed is not None and PythonCourier.developed.to_bytes() == bytes([5, 6]), "An async Python implementation keeps the DataRef it receives and returns a new one")
        Check.require(await asyncio.to_thread(Studio.weigh, "box") == "1 PolyGlue status INVALID_ARGUMENT (1): box is too heavy", "A coroutine's PolyGlueError reaches C++ with its status and message")

        courier = ServiceRegistry.get(Courier)
        Check.require(await courier.deliver("letter") == "letter delivered", "Python awaits its own implementation through the service slot")

        source = CancellationSource()
        token = source.token()
        waiting = asyncio.create_task(courier.wait(token))
        await asyncio.sleep(0.01)
        source.cancel()

        try:
            await waiting
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.CANCELLED, "A cancelled declared token ends the await with CANCELLED")
        else:
            raise AssertionError("A cancelled declared token raises PolyGlueError")

        for _ in range(1000):
            if PythonCourier.stopped:
                break

            await asyncio.sleep(0.001)

        Check.require(PythonCourier.stopped, "The Python coroutine observes the token it received")
        token.release()
        source.release()
        ServiceRegistry.clear(Courier)

    # C++ reads the async generators of a Python implementation as streams on worker threads, while the generators run on the loop that set it. A raised status ends the stream, and cancelling an endless stream closes its generator.
    @staticmethod
    async def produced() -> None:
        ServiceRegistry.set(Potter, PythonPotter())
        Check.require(await asyncio.to_thread(Studio.throw_pots) == "0:0,1:10,2:20,[bowl][][\u00e9t\u00e9]", "C++ reads records and text a Python generator yields, in order")
        Check.require(await asyncio.to_thread(Studio.drop_pot) == PolyGlueStatus.INVALID_STATE, "A generator that raises a PolyGlueError ends the stream with its status")
        Check.require(await asyncio.to_thread(Studio.sample) == 3, "C++ reads the first items of an endless generator")

        for _ in range(1000):
            if PythonPotter.stopped:
                break

            await asyncio.sleep(0.001)

        Check.require(PythonPotter.stopped, "Cancelling a stream closes the Python generator that produces it")
        Check.require(await asyncio.to_thread(Studio.tool_names) == "pencil,ruler", "C++ reads Python and C++ references a Python generator yields")
        Check.require(await asyncio.to_thread(Studio.frame_sizes) == 5, "C++ reads shared buffers a Python generator yields")
        Check.require(await asyncio.to_thread(Studio.proofed) == "[proof 0:12][proof 1:345]", "C++ reads DataRef values inside the stream items of a Python generator")
        # A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
        for photo in PythonPotter.streamed:
            photo.write(b"\x07\x07")
        Check.require(all(photo.to_bytes()[:2] == b"\x07\x07" for photo in PythonPotter.streamed), "The glue keeps no owner of a DataRef a Python generator streams inside a record")
        Check.require(await asyncio.to_thread(Studio.batched) == 1234, "C++ awaits the async iterable an async Python operation returns")
        ServiceRegistry.clear(Potter)

    # Starts a request and returns without its answer, so the event loop cancels the task as it closes.
    @staticmethod
    async def leave_request(gallery: Gallery) -> None:
        source = CancellationSource()
        left = asyncio.create_task(gallery.hold(source.token()))
        await asyncio.sleep(0)
        Check.require(not left.done(), "C++ holds the request of the thread")

    # Waits until no C++ kiln stream produces.
    @staticmethod
    async def kiln_stopped() -> bool:
        for _ in range(1000):
            if Kiln.burning() == 0:
                return True

            gc.collect()
            await asyncio.sleep(0.001)

        return False

    # Python iterates C++ streams with async for, one item at a time, and a stream closed early stops its producer.
    @staticmethod
    async def streamed() -> None:
        Check.require(await Kiln.bake("vase", 3) == "vase baked for 3 minutes", "Python awaits a static async C++ operation")

        try:
            await Kiln.bake("vase", 0)
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.INVALID_ARGUMENT and error.message == "minutes must be positive", "A failed static async operation raises its status and message")
        else:
            raise AssertionError("A failed static async operation raises PolyGlueError")

        kiln = Kiln.create()
        Check.require([piece async for piece in kiln.fire(3)] == [Point(0, 0), Point(1, 2), Point(2, 4)], "A stream of records arrives in order")
        Check.require([name async for name in kiln.names()] == ["vase", "", "\u00c9t\u00e9"], "A stream of text keeps empty and non-ASCII items")
        Check.require([item async for item in await kiln.glaze(3)] == [0, 1, 2], "An async operation returns a stream")

        try:
            async for _ in kiln.cracked():
                raise AssertionError("A cracked stream has no items")
        except PolyGlueError as error:
            Check.require(error.status is PolyGlueStatus.PROVIDER_FAILED and error.message == "The kiln cracked", "A stream that ends with a failure raises its status and its producer's message")
        else:
            raise AssertionError("A stream that ends with a failure raises PolyGlueError")

        pieces = kiln.fire(1000)
        Check.require(await anext(pieces) == Point(0, 0), "The first item of a long stream arrives")
        await pieces.aclose()

        Check.require(await AtelierChecks.kiln_stopped(), "A stream closed early stops its producer")
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: pieces.subscribe(), "A closed stream cannot subscribe again")
        unused = kiln.names()
        unused.release()

        finished = kiln.fire(2)
        Check.require(len([piece async for piece in finished]) == 2, "A stream arrives until its end")
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: finished.subscribe(), "A stream is read once")

        kiln.fire(1000)
        Check.require(await AtelierChecks.kiln_stopped(), "Dropping a stream nobody read releases its source, which stops its producer")

        Check.require([tool.name() async for tool in kiln.rulers(2)] == ["ruler", "ruler"], "A stream of interface references keeps each C++ object")
        Check.require([frame.to_bytes() async for frame in kiln.frames(3)] == [b"\x00", b"\x01\x01", b"\x02\x02\x02"], "A stream of DataRef items shares each buffer")
        prints = [proof async for proof in kiln.prints(2)]
        Check.require([proof.caption for proof in prints] == ["print 0", "print 1"] and prints[1].photo.to_bytes() == b"\x01\x09", "Python reads DataRef values inside the stream items of a C++ stream")

    # C++ reads and writes shared bytes in place, so a call copies nothing, and only filling and reading them from Python copies.
    @staticmethod
    def buffers() -> None:
        darkroom = Darkroom.create()
        photo = PolyGlueData.copy(bytes([1, 2, 3, 250]))
        copies, size = PolyGlueData.copy_count()
        Check.require(darkroom.checksum(photo) == 256, "C++ reads a view of the shared bytes")
        darkroom.invert(photo)
        Check.require(PolyGlueData.copy_count() == (copies, size), "Views pass the shared bytes without a copy")
        Check.require(photo.to_bytes() == bytes([254, 253, 252, 5]), "C++ writes the shared bytes in place")

        photo.write(b"\x09", 1)
        Check.fails(PolyGlueStatus.INVALID_ARGUMENT, lambda: photo.write(b"\x00\x00", 3), "A write past the end fails instead of being cut")
        darkroom.keep(photo.slice(1, 2))
        kept = darkroom.kept()
        Check.require(kept.size == 2 and kept.to_bytes() == bytes([9, 252]), "A kept DataRef shares the bytes of its slice")
        Check.fails(PolyGlueStatus.INVALID_STATE, lambda: photo.write(b"\x00"), "Shared bytes are read-only while another owner holds them")

        blank = darkroom.blank(3)
        Check.require(blank.to_bytes() == bytes(3), "C++ hands out new zero-filled storage")
        blank.release()
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: blank.size, "A released buffer is stale")
        Check.rejects(lambda: darkroom.checksum(b"raw"), "A view takes a PolyGlueData, not bytes")

        class PythonRetoucher(Retoucher):
            def __init__(self) -> None:
                self.views: list[PolyGlueData] = []
                self.pinned: PolyGlueData | None = None
                self.kept: list[PolyGlueData] = []
                self.noticed: PolyGlueWeakRef[Darkroom] | None = None

            def notice(self, room: PolyGlueWeakRef[Darkroom]) -> PolyGlueWeakRef[Darkroom]:
                self.noticed = room
                return room

            def pick_sighted(self, sighting: Sighting) -> PolyGlueWeakRef[Darkroom]:
                return sighting.backup if sighting.backup is not None else sighting.target

            def redirect(self, room: PolyGlueWeakRef[Darkroom], sighting: Sighting) -> Sighting:
                return Sighting(f"{sighting.name} redirected", room, sighting.target)

            def line(self, rooms: list[PolyGlueWeakRef[Darkroom]]) -> list[PolyGlueWeakRef[Darkroom]]:
                return list(reversed(rooms))

            def rooms(self, rooms: dict[str, PolyGlueWeakRef[Darkroom]]) -> dict[str, PolyGlueWeakRef[Darkroom]]:
                return {name: room for name, room in rooms.items() if name[0] in "aeiou"}

            def first(self, rooms: list[PolyGlueWeakRef[Darkroom]]) -> Success[PolyGlueWeakRef[Darkroom]] | Failure[str]:
                return Success(rooms[0]) if rooms else Failure("nobody")

            def regroup(self, crowd: Crowd) -> Crowd:
                return dataclasses.replace(crowd, members=list(reversed(crowd.members)))

            def measure(self, photo: PolyGlueData) -> int:
                self.views.append(photo)
                return sum(photo.to_bytes())

            def brighten(self, photo: PolyGlueData) -> None:
                photo.write(bytes(byte + 10 for byte in photo.to_bytes()))

            def pin(self, photo: PolyGlueData) -> None:
                self.pinned = photo

            def print(self, size: int) -> PolyGlueData:
                printed = PolyGlueData.allocate(size)
                printed.write(bytes(range(7, 7 + size)))
                return printed

            def frame(self, proof: Proof) -> Proof:
                self.kept.append(proof.photo)
                return Proof(PolyGlueData.copy(bytes(byte + 1 for byte in proof.photo.to_bytes())), f"{proof.caption} framed")

            def gather(self, photos: list[PolyGlueData], extra: PolyGlueData | None) -> list[PolyGlueData]:
                self.kept.extend(photos)
                return [extra, *reversed(photos)] if extra is not None else list(reversed(photos))

            def choose(self, photo: PolyGlueData) -> Success[PolyGlueData] | Failure[str]:
                self.kept.append(photo)
                return Success(PolyGlueData.copy(bytes(byte * 2 for byte in photo.to_bytes())))

            def shelve(self, album: dict[str, PolyGlueData]) -> dict[str, PolyGlueData]:
                self.kept.append(album["dusk"])
                return {"dawn": album["dawn"], "noon": PolyGlueData.copy(bytes([7]))}

        retoucher = PythonRetoucher()
        Check.require(Darkroom.retouch(retoucher) == "6:111213:78", "A Python implementation reads and writes lent views and hands C++ a DataRef")
        Check.fails(PolyGlueStatus.STALE_HANDLE, lambda: retoucher.views[0].to_bytes(), "A view lent to a Python implementation ends with its call")
        Check.require(retoucher.pinned is not None and retoucher.pinned.to_bytes() == bytes([11, 12, 13]), "A Python implementation keeps a DataRef after its call")
        Check.require(Darkroom.frame(retoucher) == "dawn framed:67|321|6|dawn:5|noon:7", "A Python implementation receives and returns a DataRef inside a record, a list, an optional, a result and a map")
        Check.require([photo.to_bytes() for photo in retoucher.kept] == [bytes([5, 6]), bytes([1]), bytes([2]), bytes([3]), bytes([6])], "A Python implementation keeps a DataRef from other values after the call")
        bundled = darkroom.bundle(Proof(PolyGlueData.copy(bytes([8])), "dusk"), PolyGlueData.copy(bytes([9])))
        album = darkroom.album_of(PolyGlueData.copy(bytes([3])))
        Check.require(list(album) == ["photo"] and album["photo"].to_bytes() == bytes([3]), "A Python caller receives a DataRef inside a map")
        picked = darkroom.pick(PolyGlueData.copy(bytes([4])))
        Check.require(isinstance(picked, Success) and picked.value.to_bytes() == bytes([4]) and darkroom.pick(None) == Failure("missing"), "A Python caller receives a DataRef inside a result")
        Check.require([photo.to_bytes() for photo in bundled] == [bytes([8]), bytes([9])] and len(darkroom.bundle(Proof(PolyGlueData.copy(bytes([8])), "dusk"), None)) == 1, "A Python caller passes and receives a DataRef inside a record, an optional and a list")

        negatives: list[PolyGlueData] = []

        def tint(photo: PolyGlueData, negative: PolyGlueData) -> PolyGlueData:
            offset = negative.to_bytes()[0]
            photo.write(bytes(byte + offset for byte in photo.to_bytes()))
            negatives.append(negative)
            return PolyGlueData.copy(bytes([4, 2]))

        Check.require(Darkroom.tint(tint) == "101112:42", "A Python function writes a lent view and hands C++ a DataRef")
        Check.require(negatives[0].to_bytes() == bytes([9]), "A Python function keeps a DataRef after its call")

        # A weak reference never keeps its darkroom alive. C++ keeps one, a Python implementation receives and returns one, and every copy locks to None once the last owner is released.
        room = Darkroom.create()
        keeper = Darkroom.create()
        weak = Darkroom.weaken(room)
        Check.require(not weak.is_empty and AtelierChecks.live(weak), "Python weakens a darkroom that C++ implements")
        keeper.remember(weak)
        Check.require(AtelierChecks.live(keeper.recall()), "C++ keeps a weak reference Python passed and returns a copy")
        Check.require(keeper.recognize(retoucher, weak) == "live", "A Python implementation receives and returns a weak reference")
        # A sighting crosses with its target and optional backup, and C++ marks its name. C++ then hands it to the Python retoucher, which picks the backup and redirects the sighting to it.
        other = Darkroom.create()
        room.keep(PolyGlueData.copy(b"room"))
        other.keep(PolyGlueData.copy(b"other"))
        backup = Darkroom.weaken(other)
        sighted = keeper.resight(Sighting("door", weak, backup))
        Check.require(sighted.name == "door!" and AtelierChecks.kept_by(sighted.target) == b"room" and sighted.backup is not None and AtelierChecks.kept_by(sighted.backup) == b"other", "A weak reference crosses inside a record and an optional")
        Check.require(keeper.resight(Sighting("gate", weak, None)).backup is None, "An absent optional weak reference crosses as None")
        relayed = keeper.relay_sighting(retoucher, Sighting("hall", weak, backup))
        Check.require(relayed.name == "hall redirected" and AtelierChecks.kept_by(relayed.target) == b"other" and relayed.backup is not None and AtelierChecks.kept_by(relayed.backup) == b"room", "A Python implementation receives and returns weak references inside values")
        # A list, a map and a result of weak references cross into C++ and into the Python retoucher, and every copy stays weak.
        roster = keeper.roster(retoucher, [weak, backup], {"attic": weak, "barn": backup, "oak": backup})
        Check.require([AtelierChecks.kept_by(item) for item in roster] == [b"room", b"other", b"room", b"room", b"other"], "Lists, maps and results of weak references cross both ways")
        occupant = keeper.occupant({"attic": weak}, "attic")
        Check.require(isinstance(occupant, Success) and AtelierChecks.kept_by(occupant.value) == b"room", "A result holds a weak reference")
        Check.require(keeper.occupant({"attic": weak}, "cellar") == Failure("cellar is empty"), "A result fails without a weak reference")
        # A record carries weak references in a list, a map and a result, into C++ and into the Python retoucher.
        crowd = Crowd([weak, backup], {"attic": weak}, Success(backup))
        crowds = [keeper.regroup(crowd), keeper.relay_crowd(retoucher, crowd)]
        regrouped_both = all([AtelierChecks.kept_by(item) for item in regrouped.members] == [b"other", b"room"] and AtelierChecks.kept_by(regrouped.rooms["attic"]) == b"room" and isinstance(regrouped.lead, Success) and AtelierChecks.kept_by(regrouped.lead.value) == b"other" for regrouped in crowds)
        Check.require(regrouped_both, "A record holds weak references in a list, a map and a result")
        other.release()
        Check.require([AtelierChecks.kept_by(item) for item in keeper.roster(retoucher, [weak, backup], {})] == [b"room", b"room"], "A released darkroom drops out of the roster")
        room.release()
        Check.require(not any(AtelierChecks.live(item) for item in roster) and isinstance(occupant, Success) and not AtelierChecks.live(occupant.value), "Weak references in lists and results lock to None once the last owner is released")
        Check.require(not any(AtelierChecks.live(item) for regrouped in crowds for item in [*regrouped.members, *regrouped.rooms.values()]), "Weak references a record holds lock to None once the last owner is released")
        Check.require(not AtelierChecks.live(weak) and not AtelierChecks.live(keeper.recall()) and not AtelierChecks.live(sighted.target) and not AtelierChecks.live(relayed.target), "Every weak copy locks to None once the last owner is released")
        Check.require(retoucher.noticed is not None and not AtelierChecks.live(retoucher.noticed) and keeper.recognize(retoucher, weak) == "gone", "A weak reference a Python implementation kept locks to None too")
        Check.fails(PolyGlueStatus.INVALID_ARGUMENT, lambda: Darkroom.weaken(retoucher), "A Python implementation has no native owner to weaken")

    # Weak references cross async operations directly and inside records, into C++ and into the coroutine of the Python courier, and each one stays weak.
    @staticmethod
    async def weakly_awaited(gallery: Gallery) -> None:
        ServiceRegistry.set(Courier, PythonCourier())
        room = Darkroom.create()
        other = Darkroom.create()
        room.keep(PolyGlueData.copy(b"room"))
        other.keep(PolyGlueData.copy(b"other"))
        weak = Darkroom.weaken(room)
        crowd = Crowd([weak, Darkroom.weaken(other)], {"attic": weak}, Failure("nobody"))
        noticed = await gallery.notice_later(weak)
        later = [await gallery.regroup_later(weak, crowd), await gallery.relay_later(ServiceRegistry.get(Courier), weak, crowd)]
        regrouped_both = all([AtelierChecks.kept_by(item) for item in regrouped.members] == [b"other", b"room"] and AtelierChecks.kept_by(regrouped.rooms["attic"]) == b"room" and isinstance(regrouped.lead, Success) and AtelierChecks.kept_by(regrouped.lead.value) == b"room" for regrouped in later)
        Check.require(AtelierChecks.kept_by(noticed) == b"room" and regrouped_both, "Weak references cross async operations both ways")
        courier = ServiceRegistry.get(Courier)
        streamed = [member async for member in gallery.members(crowd)] + [member async for member in gallery.relay_members(courier, crowd)]
        streamed_crowds = [item async for item in gallery.crowds(crowd)] + [item async for item in gallery.relay_crowds(courier, crowd)]
        crowd_members = [[AtelierChecks.kept_by(member) for member in item.members] for item in streamed_crowds]
        Check.require([AtelierChecks.kept_by(member) for member in streamed] == [b"room", b"other", b"room", b"other"] and crowd_members == [[b"room", b"other"], [b"room", b"other"], [b"other", b"room"]], "Weak references cross streams both ways")
        room.release()
        other.release()
        held = [noticed, *streamed, *(item for regrouped in [*later, *streamed_crowds] for item in [*regrouped.members, *regrouped.rooms.values()])]
        Check.require(not any(AtelierChecks.live(item) for item in held), "Weak references from async operations and streams lock to None once the last owner is released")
        ServiceRegistry.clear(Courier)

    # Locks a weak darkroom and reads the photo it keeps, which tells the darkrooms apart, releasing the strong reference at once.
    @staticmethod
    def kept_by(weak: PolyGlueWeakRef[Darkroom]) -> bytes | None:
        locked = weak.lock()

        if locked is None:
            return None

        photo = locked.kept().to_bytes()
        locked.release()
        return photo

    # Locks a weak darkroom and releases the strong reference at once, so the check never keeps the darkroom alive.
    @staticmethod
    def live(weak: PolyGlueWeakRef[Darkroom]) -> bool:
        locked = weak.lock()

        if locked is None:
            return False

        locked.release()
        return True

    # Dates, instants, durations and uuids cross both ways exactly, including the edges of their ranges, and values Python cannot hold fail instead of being rounded.
    @staticmethod
    def times() -> None:
        defaults = Voucher(code="spring", day=datetime.date(2028, 2, 29), opens=PolyGlueTimestamp(-1), lasts=PolyGlueDuration(5_400_000_000_000), stamp=b"\x00\x7f\xff", expires=PolyGlueTimestamp(253_402_300_799_999_999), grace=PolyGlueDuration(-(1 << 63)), seal=b"\x01\x02")
        Check.require(Voucher(code="spring") == defaults, "A voucher takes the exact defaults of its dates, times and bytes")

        booking_id = uuid.UUID("0123abcd-4567-89ef-0123-456789abcdef")
        start = PolyGlueTimestamp.from_datetime(datetime.datetime(2026, 12, 7, 9, 30, tzinfo=datetime.timezone(datetime.timedelta(hours=-3))))
        booking = Booking(id=booking_id, day=datetime.date(2024, 2, 28), start=start, length=PolyGlueDuration(1_500), reminder=None)
        moved = Studio.postpone(booking)
        Check.require(moved.id == booking_id and moved.day == datetime.date(2024, 2, 29), "A uuid keeps its bytes and a date moves one calendar day")
        Check.require(moved.start == PolyGlueTimestamp(start.microseconds + 1) and moved.start.to_datetime() == datetime.datetime(2026, 12, 7, 12, 30, 0, 1, tzinfo=datetime.UTC), "An instant keeps its microseconds and reads back in UTC")
        Check.require(moved.length == PolyGlueDuration(3_000) and moved.reminder == PolyGlueTimestamp(moved.start.microseconds - 3_600_000_000), "A duration keeps its nanoseconds and an optional instant crosses")

        early = Studio.postpone(Booking(id=uuid.UUID(int=0), day=datetime.date(1, 1, 1), start=PolyGlueTimestamp(-(1 << 63) + 3_600_000_000), length=PolyGlueDuration(-7), reminder=None))
        Check.require(early.day == datetime.date(1, 1, 2) and early.start == PolyGlueTimestamp(-(1 << 63) + 3_600_000_001) and early.length == PolyGlueDuration(-14), "The edges of each range cross exactly")
        Check.fails(PolyGlueStatus.INVALID_DESCRIPTOR, lambda: Studio.postpone(Booking(id=booking_id, day=datetime.date.max, start=start, length=PolyGlueDuration(0), reminder=None)), "A day after the year 9999 is rejected")
        Check.rejects(lambda: Studio.postpone(Booking(id=booking_id, day=datetime.datetime(2026, 1, 1), start=start, length=PolyGlueDuration(0), reminder=None)), "A datetime is not a calendar date")
        Check.rejects(lambda: PolyGlueTimestamp.from_datetime(datetime.date(2026, 1, 1)), "A timestamp comes from a datetime")
        Check.require(PolyGlueDuration.from_timedelta(datetime.timedelta(days=-1, microseconds=1)) == PolyGlueDuration(-86_399_999_999_000), "A negative timedelta converts exactly")

        agenda = Agenda(days=[datetime.date(1, 1, 1), datetime.date(9999, 12, 31)], starts=[start, PolyGlueTimestamp(-(1 << 63))], lengths=[PolyGlueDuration(-7)], ids=[booking_id, uuid.UUID(int=0), booking_id], groups=[{"oak"}, set()], tables=[{"oak": 2}, {}])
        reversed_agenda = Studio.reverse(agenda)
        Check.require(reversed_agenda.days == (datetime.date(9999, 12, 31), datetime.date(1, 1, 1)) and reversed_agenda.starts == (PolyGlueTimestamp(-(1 << 63)), start) and reversed_agenda.lengths == (PolyGlueDuration(-7),), "Lists of dates, instants and durations keep every value in order")
        Check.require(reversed_agenda.ids == (booking_id, uuid.UUID(int=0), booking_id), "A list of uuid values keeps duplicates")
        Check.require(reversed_agenda.groups == (frozenset(), frozenset({"oak"})) and dict(reversed_agenda.tables[1]) == {"oak": 2} and isinstance(reversed_agenda.tables[0], types.MappingProxyType), "Lists of sets and maps keep each element's keys")
        Check.rejects(lambda: Studio.reverse(dataclasses.replace(agenda, days=[datetime.datetime(2026, 1, 1)])), "A datetime in a list of dates is rejected")

        for action, message in ((lambda: PolyGlueTimestamp.from_datetime(datetime.datetime(2026, 1, 1)), "A naive datetime is not an instant"), (lambda: PolyGlueDuration(1_500).to_timedelta(), "A timedelta would round nanoseconds"), (lambda: PolyGlueDuration(1 << 63), "A duration stays in the 64-bit range")):
            try:
                action()
            except ValueError:
                continue

            raise AssertionError(f"{message}: no ValueError")

    # The framing module compiles into the same app binary as atelier, and atelier passes its records, enums and interfaces.
    @staticmethod
    def modules() -> None:
        Check.require(Frame.area(3, 4) == 12, "A second module of the app binary calls C++")
        Check.require(Studio.widen(Mat(width=3, tone=Tone.IVORY)) == Mat(width=5, tone=Tone.BLACK), "A record and an enum of an imported module cross")
        Check.require(Studio.visit(Score(value=80, visits=2)) == TallyInt32(value=80, visits=3), "A generic instance the framing module owns crosses through atelier")
        Check.require(Studio.recount(TallyPoint(value=Point(x=2, y=3), visits=4)) == TallyPoint(value=Point(x=2, y=3), visits=5), "Atelier creates an instance of the framing module's generic record")
        Check.require(Studio.latest(TallyListPoint(value=[Point(x=1, y=1), Point(x=2, y=3)], visits=2)) == TallyOptionalPoint(value=Point(x=2, y=3), visits=2), "Instances over a list and an optional of records cross from Python")
        Check.require(Studio.latest(TallyListPoint(value=[], visits=0)).value is None, "An empty history has no latest point")
        Check.require(Studio.mats([Tone.BLACK, Tone.IVORY]) == (Mat(width=0, tone=Tone.BLACK), Mat(width=1, tone=Tone.IVORY)), "A list of an imported record crosses")

        class PythonHanger(Hanger):
            def hang(self, title: str, mat: Mat) -> str:
                return f"{title} on a {mat.tone.name.lower()} mat of {mat.width}"

        Check.require(Studio.hang(PythonHanger(), "Dawn") == "Dawn on a black mat of 4", "A Python implementation of an imported interface crosses")
        relayed = Studio.relay(TallyHanger(value=PythonHanger(), visits=1))
        Check.require(relayed.visits == 2 and relayed.value.hang("Dusk", Mat(width=2, tone=Tone.IVORY)) == "Dusk on a ivory mat of 2", "An instance over an interface reference carries a Python hanger through C++")
        stamped = Studio.stamp(TallyDataRef(value=PolyGlueData.copy(bytes([1, 2, 3])), visits=1))
        Check.require(stamped.visits == 2 and stamped.value.to_bytes() == bytes([1, 2, 3]), "An instance over a DataRef carries Python bytes through C++")

        class PythonRail(Rail):
            def hang(self, title: str, mat: Mat) -> str:
                return f"{title} on a python rail"

            def capacity(self) -> int:
                return 3

        rail = Studio.rail()
        Check.require(isinstance(rail, Rail) and rail.capacity() == 6 and rail.hang("Noon", Mat(width=5, tone=Tone.BLACK)) == "Noon on a rail of 5", "A C++ rail inherits the hanger of the framing module")
        Check.require(Studio.capacity_of(rail) == 6 and Studio.capacity_of(PythonRail()) == 3 and Studio.capacity_of(PythonHanger()) == -1, "A rail passed as a framing hanger casts down in C++")
        Check.require(isinstance(Studio.rehang(PythonRail()), Rail) and isinstance(Studio.rehang(rail), Rail), "A rail received as a framing hanger becomes a Rail")
        ServiceRegistry.set(Hanger, PythonRail())
        Check.require(isinstance(ServiceRegistry.get(Hanger), Rail) and Studio.capacity_of(ServiceRegistry.get(Hanger)) == 3, "A Python rail stored in the framing hanger slot keeps its derived interface")
        ServiceRegistry.clear(Hanger)

    @staticmethod
    def run() -> None:
        studio = Studio.create("Hello")
        AtelierChecks.values(studio)
        AtelierChecks.rejections(studio)
        AtelierChecks.guests(studio)
        AtelierChecks.lifetimes()
        AtelierChecks.services()
        AtelierChecks.created()
        AtelierChecks.modules()
        AtelierChecks.constants()
        AtelierChecks.times()
        AtelierChecks.collections()
        AtelierChecks.results()
        AtelierChecks.generics()
        AtelierChecks.inheritance()
        AtelierChecks.callbacks()
        AtelierChecks.cancellation()
        AtelierChecks.asynchronous()
        AtelierChecks.buffers()
        LifecycleChecks.run()
        CameraChecks.run()
        SubscriptionsChecks.run()
        # The studio still holds the guest of an earlier check.
        studio.release()
        AtelierChecks.detached()
        asyncio.run(ClosedCallerChecks.run())
        print(f"Python bindings passed on CPython {sys.version_info.major}.{sys.version_info.minor}")


if __name__ == "__main__":
    AtelierChecks.run()
