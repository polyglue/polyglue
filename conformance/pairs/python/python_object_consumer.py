import threading

from pairs.api import NamedCounter, ObjectPartner
from polyglue_support.status import PolyGlueStatus
from python_counter import PythonCounter
from python_named_counter import PythonNamedCounter
from python_recorder import PythonRecorder


# Exchanges objects and callbacks with a partner from Python and records each passed case.
class PythonObjectConsumer:
    def __init__(self, partner: ObjectPartner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    def verify(self) -> None:
        self.verify_own_objects()
        self.verify_created_objects()
        self.verify_inheritance()
        self.verify_callbacks()

    # The caller implements these counters and the partner uses them.
    def verify_own_objects(self) -> None:
        own = PythonCounter("till", 5)
        other = PythonCounter("door", 50)
        self.require_input(self.partner.use_counter(own, 2) == "till:7", "both-directions")
        self.require_input(own.total == 7 and other.total == 50, "identity")
        self.require_round_trip(self.partner.echo_counter(own).add(3) == 10 and own.total == 10 and other.total == 50, "identity")

    # The partner implements these counters and the caller uses them.
    def verify_created_objects(self) -> None:
        first = self.partner.create_counter("one", 1)
        second = self.partner.create_counter("two", 100)
        self.require_input(first.label() == "one" and second.label() == "two", "factory")
        self.require_input(first.add(1) == 2 and second.add(1) == 101 and first.add(1) == 3, "multiple-objects")
        self.require_round_trip(self.partner.echo_counter(first).add(1) == 4 and first.add(1) == 5, "factory")
        self.require_round_trip(self.partner.echo_counter(second).add(1) == 102 and first.add(1) == 6, "multiple-objects")
        self.require_round_trip(self.partner.use_counter(first, 4) == "one:10" and first.add(1) == 11, "both-directions")

    # A derived counter returns as its base, and Python receives it as the most derived interface it implements.
    def verify_inheritance(self) -> None:
        own = PythonNamedCounter("desk", "Ana")
        self.require_input(self.partner.use_named(own, 4) == "desk:Ana:4" and own.add(1) == 5, "inheritance")
        created = self.partner.create_named("safe", "Bia")
        echoed = self.partner.echo_named(created)
        plain = self.partner.create_counter("one", 1)
        derived = isinstance(echoed, NamedCounter) and echoed.owner() == "Bia" and not isinstance(plain, NamedCounter)
        self.require_round_trip(echoed.add(6) == 6 and created.add(1) == 7 and derived, "inheritance")

    def verify_callbacks(self) -> None:
        threads: list[int] = []

        def step(value: int) -> int:
            threads.append(threading.get_ident())
            return value + 10

        scoped = self.partner.call_scoped(step) == 36 and len(threads) == 3
        self.require_callback(scoped and self.partner.refuses_late_step() and len(threads) == 3, "scoped")
        self.partner.keep(step)
        kept = self.partner.call_kept(7) == 17 and len(threads) == 4
        self.partner.forget()
        self.require_callback(kept and self.recorder.failure(lambda: self.partner.call_kept(7)) != PolyGlueStatus.OK and len(threads) == 4, "retained")
        self.require_callback(self.partner.call_once(step, 1) and len(threads) == 5, "one-shot")
        self.require_callback(self.partner.call_from_thread(step, 8) == 18 and len(threads) == 6 and threads[-1] != threading.get_ident(), "thread-affinity")
        created = self.partner.create_step(20)
        self.require_callback(created(2) == 22 and self.partner.call_scoped(created) == 66, "return-values")

    def require_input(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"interfaces.interface.{name}", "input-output")

    def require_round_trip(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"interfaces.interface.{name}", "round-trip")

    def require_callback(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"callbacks.callback.{name}", "callback-and-stream")
