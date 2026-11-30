from dataclasses import dataclass

from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeImport:
    module: tuple[str, ...]
    prefix: str
    types: tuple[NativeType, ...]
