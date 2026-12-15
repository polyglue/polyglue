import dataclasses

from atelier.api import Brand, Caption, Forge, Inventory, Printer, Progress, SeatError, Shelf, Studio, Survey
from atelier_pencil import PythonPencil
from polyglue_support.cancellation_token import CancellationToken
from polyglue_support.failure import Failure
from polyglue_support.success import Success


# The app's label printer. The IDL names it, so the generated code creates it the first time any language uses the printer service.
class PythonPrinter(Printer):
    created = 0
    # The retained progress C++ hands over, and the scoped caption kept past its call, which the check calls later.
    followed: Progress | None = None
    escaped: Caption | None = None
    # A token the printer keeps observing after the call that lent it.
    observed: CancellationToken | None = None

    def __init__(self) -> None:
        PythonPrinter.created += 1

    def label(self, text: str) -> str:
        return f"[{text}]"

    # Adds one element to the samples, labels, tags and stock, so every collection kind crosses from C++ into Python and back.
    # Asks the C++ function for a tool and names it.
    def craft(self, forge: Forge) -> str:
        return forge("ruler").name()

    # Returns a caption function that C++ owns after this call.
    def titler(self, prefix: str) -> Caption:
        return lambda title: prefix + title

    def recaption(self, title: str, caption: Caption | None) -> str:
        return title if caption is None else caption(title)

    def survey(self, count: int, survey: Survey) -> int:
        return survey(count, lambda done, total: done % 2 == 1)

    def brand(self, brand: Brand) -> str:
        return brand("<")("x")

    def frame(self, title: str, caption: Caption) -> str:
        PythonPrinter.escaped = caption
        return caption(title)

    # Counts to the limit while the token reports no cancellation, and keeps a retained token to observe later.
    def count(self, limit: int, token: CancellationToken) -> int:
        PythonPrinter.observed = token.retain()
        return -1 if token.is_cancelled else limit

    def follow(self, progress: Progress) -> None:
        PythonPrinter.followed = progress

    # Up to ten seats are confirmed, none means the studio is closed and more means it is full.
    def vet(self, seats: int) -> Success[str] | Failure[SeatError]:
        if seats == 0:
            return Failure(SeatError.CLOSED)

        return Success(f"{seats} seats") if seats <= 10 else Failure(SeatError.FULL)

    # Reads the borrowed ruler of the shelf and returns a shelf whose references it hands over: a Python pencil and a C++ brush.
    def shelve(self, shelf: Shelf) -> Shelf:
        return Shelf(label=f"{shelf.label} {shelf.tool.name()}", tool=PythonPencil(), spare=Studio.brush() if shelf.spare is None else shelf.spare)

    def recount(self, inventory: Inventory) -> Inventory:
        return dataclasses.replace(inventory, samples=(*inventory.samples, len(inventory.labels)), labels=(*inventory.labels, "py"), tags=inventory.tags | {"py"}, stock={**inventory.stock, "py": sum(inventory.stock.values())})
