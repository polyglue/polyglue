from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class AbiProfile:
    name: str
    pointer_size: int
    condition: str
