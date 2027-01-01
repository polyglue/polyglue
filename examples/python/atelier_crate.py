from collections.abc import AsyncIterator, Mapping, Sequence

from atelier.labeled_crate import LabeledCrate
from framing.mat import Mat
from polyglue_support.failure import Failure
from polyglue_support.success import Success


# A Python crate of the atelier module. Every operation but the last one comes from the framing module, with its containers and its stream.
class PythonCrate(LabeledCrate):
    def __init__(self, mats: tuple[Mat, ...]) -> None:
        self.mats = mats

    def stock(self, first: Mat | None) -> Sequence[Mat]:
        return self.mats if first is None else [first]

    def named(self, mats: Mapping[str, Mat]) -> Success[Sequence[Mat]] | Failure[str]:
        return Success(list(mats.values())) if mats else Failure("empty")

    async def deliveries(self) -> AsyncIterator[Mat]:
        for mat in self.mats:
            yield mat

    def label(self) -> str:
        return "fragile"
