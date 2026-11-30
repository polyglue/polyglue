from dataclasses import dataclass

from polyglue.abi_field import AbiField


@dataclass(frozen=True, slots=True)
class AbiLayout:
    profile: str
    size: int
    alignment: int
    fields: tuple[AbiField, ...]
