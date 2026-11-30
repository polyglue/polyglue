from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class AbiField:
    name: str
    type: str
    offset: int
    size: int
    alignment: int
