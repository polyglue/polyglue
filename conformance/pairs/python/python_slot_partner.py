from pairs.api import Clerk, SlotPartner
from polyglue_support.services import ServiceRegistry
from python_clerk import PythonClerk


# The partner that Python implements for the service slot of Clerk.
class PythonSlotPartner(SlotPartner):
    def set_clerk(self, number: int) -> None:
        ServiceRegistry.set(Clerk, PythonClerk(number))

    def clear_clerk(self) -> None:
        ServiceRegistry.clear(Clerk)

    def notify_clerk(self) -> None:
        ServiceRegistry.notify(Clerk)
