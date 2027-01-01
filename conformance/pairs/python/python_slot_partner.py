from pairs.clerk import Clerk
from pairs.slot_partner import SlotPartner
from polyglue_support.services import ServiceRegistry
from python_clerk import PythonClerk


# The partner that Python implements for the service slot of Clerk.
class PythonSlotPartner(SlotPartner):
    def set_clerk(self, number: int) -> None:
        ServiceRegistry.set(Clerk, PythonClerk(number))

    def clear_clerk(self) -> None:
        ServiceRegistry.clear(Clerk)
