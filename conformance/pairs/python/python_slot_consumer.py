import time

from pairs.api import Clerk, SlotPartner
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from python_recorder import PythonRecorder


# Reaches the clerk of a partner through its slot from Python and records each passed case.
class PythonSlotConsumer:
    def __init__(self, partner: SlotPartner, provider: str) -> None:
        self.partner = partner
        self.provider = provider
        self.recorder = PythonRecorder(provider)

    def verify(self) -> None:
        ServiceRegistry.clear(Clerk)
        clerk = ServiceRegistry.get(Clerk)
        self.require(PythonSlotConsumer.is_empty(clerk), "missing-service")
        signals: list[None] = []
        observation = ServiceRegistry.observe(Clerk, lambda: signals.append(None))
        count = len(signals)
        self.partner.set_clerk(1)
        was_set = PythonSlotConsumer.signaled(signals, count)
        self.require(self.holds(clerk, 1), "set")
        count = len(signals)
        self.partner.notify_clerk()
        notified = PythonSlotConsumer.signaled(signals, count)
        self.partner.set_clerk(2)
        self.require(self.holds(clerk, 2), "replace")
        observation.release()
        count = len(signals)
        self.partner.clear_clerk()
        self.require(was_set and notified and len(signals) == count, "observe")
        self.require(PythonSlotConsumer.is_empty(clerk), "clear")

    @staticmethod
    def is_empty(clerk: Clerk) -> bool:
        return not ServiceRegistry.contains(Clerk) and PythonRecorder.failure(clerk.name) == PolyGlueStatus.MISSING_SERVICE

    def holds(self, clerk: Clerk, number: int) -> bool:
        return ServiceRegistry.contains(Clerk) and clerk.name() == f"{self.provider}:{number}"

    # Waits up to ten seconds for a signal after the counted ones.
    @staticmethod
    def signaled(signals: list[None], count: int) -> bool:
        for _ in range(10_000):
            if len(signals) > count:
                return True

            time.sleep(0.001)

        return False

    def require(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"services.slot.{name}", "input-output")
