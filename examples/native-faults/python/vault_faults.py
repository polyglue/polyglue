import ctypes
import gc
import weakref
from collections.abc import Callable

from polyglue_support.error import PolyGlueError
from polyglue_support.failure import Failure
from polyglue_support.native_binary import NativeBinary
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from polyglue_support.success import Success
from vault.entry import Entry
from vault.kind import Kind
from vault.refusal import Refusal
from vault.vault import Vault


class Controls:
    """The fault injector and the vault's service slot, reached through ctypes on the app binary the generated Python opens."""

    def __init__(self) -> None:
        library = ctypes.CDLL(NativeBinary.open().__file__)
        self.install = library.vault_faults_install
        self.install.restype = None
        self.arm = library.vault_faults_arm
        self.arm.argtypes = [ctypes.c_int64]
        self.arm.restype = None
        self.disarm = library.vault_faults_disarm
        self.disarm.restype = ctypes.c_int32
        self.live = library.vault_faults_live
        self.live.restype = ctypes.c_int64
        self.clear = library.vault_faults_clear
        self.clear.restype = None


class AuditSentinel:
    """The object an audit callable captures, so the sweep can prove the bridge drops the callable it retained once the call ends."""

    def line(self, entry: Entry) -> str:
        return f"audited {entry.label} {len(entry.tags)}"


class Sweep:
    """Fails every C++ allocation of the extension module in turn, from the Python proxy through the generated CPython bridge into the C++ vault and back into a Python callable. Each call must either return the exact result or raise a typed PolyGlueError or MemoryError, and must leave no allocation behind."""

    def __init__(self, controls: Controls) -> None:
        self.controls = controls
        self.scenario = ""
        self.point = -1

    def expect(self, condition: bool, what: str) -> None:
        if not condition:
            raise AssertionError(f"{self.scenario}: allocation point {self.point} failed the check: {what}")

    @staticmethod
    def entry() -> Entry:
        return Entry(label="rent", cents=1200, kind=Kind.WITHDRAWAL, receipt=bytes([0, 255, 128]), tags=["home", "monthly"], memo="\u00e9 paid")

    def store(self, vault: Vault) -> None:
        stored = vault.store(Sweep.entry())
        self.expect(stored.label == "main: rent", "the stored label")
        self.expect(stored.receipt == bytes([0, 255, 128]), "the stored receipt")
        self.expect(list(stored.tags) == ["home", "monthly", "kept"], "the stored tags")
        self.expect(stored.memo == "\u00e9 paid", "the stored memo")

    def labels(self, vault: Vault) -> None:
        self.expect(list(vault.labels("home ")) == ["home rent", "home food"], "the labels")

    def totals(self, vault: Vault) -> None:
        food = Entry(label="food", cents=300, kind=Kind.WITHDRAWAL, receipt=b"", tags=[], memo=None)
        self.expect(dict(vault.totals([Sweep.entry(), Sweep.entry(), food])) == {"rent": 2400, "food": 300}, "the totals")

    def find(self, vault: Vault) -> None:
        found = vault.find("rent")
        self.expect(found is not None and found.memo == "monthly", "the found entry")
        self.expect(vault.find(None) is None, "the missing entry")

    def withdraw(self, vault: Vault) -> None:
        self.expect(vault.withdraw(40) == Success(60), "the allowed withdrawal")
        self.expect(vault.withdraw(400) == Failure(Refusal.OVERDRAWN), "the refused withdrawal")

    def review(self, vault: Vault) -> None:
        sentinel = AuditSentinel()
        released = weakref.ref(sentinel)
        failure: PolyGlueError | MemoryError | None = None
        audited = ""

        # The traceback of a failure keeps the frames of the call alive, and with them the callable, so the sweep drops it before it checks the release.
        try:
            audited = vault.review(sentinel.line)
        except (PolyGlueError, MemoryError) as error:
            failure = error.with_traceback(None)

        del sentinel
        self.expect(released() is None, "the callable the bridge retained is released")

        if failure is not None:
            raise failure

        self.expect(audited == "audited coffee 2", "the audit line")

    def branch(self, vault: Vault) -> None:
        branch = vault.branch("north")

        try:
            self.expect(list(branch.labels("")) == ["rent", "food"], "the branch labels")
            self.expect(branch.store(Sweep.entry()).label == "main/north: rent", "the branch label")
        finally:
            branch.release()

    def offices(self, vault: Vault) -> None:
        offices = vault.offices(["north", "south"])

        try:
            self.expect(list(offices) == ["north", "south"], "the offices")
            self.expect([kept.store(Sweep.entry()).label for kept in offices["south"].vaults] == ["main/south/front: rent", "main/south/back: rent"], "the vaults of an office")
        finally:
            for office in offices.values():
                for kept in office.vaults:
                    kept.release()

    def sweep(self, vault: Vault, name: str, call: Callable[[Vault], None]) -> int:
        self.scenario = name

        # A first call creates what the runtime keeps for the process, so the sweep starts from a settled baseline.
        self.point = -1
        call(vault)
        point = 0

        while True:
            self.point = point
            baseline = self.controls.live()
            completed = False
            self.controls.arm(point)

            try:
                call(vault)
                completed = True
            except PolyGlueError as error:
                self.expect(error.status in (PolyGlueStatus.RESOURCE_EXHAUSTED, PolyGlueStatus.PROVIDER_FAILED), f"the error status {error.status!r}")
            except MemoryError:
                # CPython reports an allocation that fails inside an extension module as MemoryError, the way C++ reports std::bad_alloc.
                pass

            fired = self.controls.disarm() != 0
            gc.collect()
            self.expect(self.controls.live() == baseline, f"the live allocations, {self.controls.live() - baseline} left")

            if not fired:
                self.expect(completed, "the call without an injected failure")
                return point

            point += 1

    def run(self) -> None:
        self.controls.install()
        vault = ServiceRegistry.get(Vault)
        scenarios = [
            ("store a record", self.store),
            ("list labels", self.labels),
            ("sum a list of records", self.totals),
            ("find an optional record", self.find),
            ("return a business result", self.withdraw),
            ("call back the caller", self.review),
            ("return an interface", self.branch),
            ("return nested interfaces", self.offices),
        ]
        points = 0

        for name, call in scenarios:
            reached = self.sweep(vault, name, call)
            self.expect(reached > 0, "an allocation point")
            print(f"{name:<26} {reached} allocation points")
            points += reached

        vault.release()
        self.controls.clear()
        print(f"Generated Python bridge fault sweep passed: {len(scenarios)} calls, {points} injected failures")


if __name__ == "__main__":
    Sweep(Controls()).run()
