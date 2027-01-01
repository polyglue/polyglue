from pairs.clerk import Clerk
from pairs.slot_partner import SlotPartner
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
        self.partner.set_clerk(1)
        self.require(self.holds(clerk, 1), "set")
        self.partner.set_clerk(2)
        self.require(self.holds(clerk, 2), "replace")
        self.partner.clear_clerk()
        self.require(PythonSlotConsumer.is_empty(clerk), "clear")

    @staticmethod
    def is_empty(clerk: Clerk) -> bool:
        return not ServiceRegistry.contains(Clerk) and PythonRecorder.failure(clerk.name) == PolyGlueStatus.MISSING_SERVICE

    def holds(self, clerk: Clerk, number: int) -> bool:
        return ServiceRegistry.contains(Clerk) and clerk.name() == f"{self.provider}:{number}"

    def require(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"services.slot.{name}", "input-output")
