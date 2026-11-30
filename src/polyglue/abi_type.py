from dataclasses import dataclass

from polyglue.abi_layout import AbiLayout


@dataclass(frozen=True, slots=True)
class AbiType:
    name: str
    kind: str
    ownership: str
    tags: tuple[int, ...]
    layouts: tuple[AbiLayout, ...]
