import dataclasses

from atelier.api import Inventory, Printer, SeatError
from polyglue_support.failure import Failure
from polyglue_support.success import Success


# The app's label printer. The IDL names it, so the generated code creates it the first time any language uses the printer service.
class PythonPrinter(Printer):
    created = 0

    def __init__(self) -> None:
        PythonPrinter.created += 1

    def label(self, text: str) -> str:
        return f"[{text}]"

    # Adds one element to the samples, labels, tags and stock, so every collection kind crosses from C++ into Python and back.
    # Up to ten seats are confirmed, none means the studio is closed and more means it is full.
    def vet(self, seats: int) -> Success[str] | Failure[SeatError]:
        if seats == 0:
            return Failure(SeatError.CLOSED)

        return Success(f"{seats} seats") if seats <= 10 else Failure(SeatError.FULL)

    def recount(self, inventory: Inventory) -> Inventory:
        return dataclasses.replace(inventory, samples=(*inventory.samples, len(inventory.labels)), labels=(*inventory.labels, "py"), tags=inventory.tags | {"py"}, stock={**inventory.stock, "py": sum(inventory.stock.values())})
