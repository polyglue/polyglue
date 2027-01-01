from dataclasses import dataclass

from polyglue.native_alias import NativeAlias
from polyglue.native_enum import NativeEnum
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeImport:
    module: tuple[str, ...]
    prefix: str
    types: tuple[NativeType, ...]
    # The specialize names the dependency gives the generic instances it owns and this module uses, which hosts without type aliases name those instances after.
    aliases: tuple[NativeAlias, ...] = ()
    # The enums and flags of the dependency that this module uses, whose members its defaults and constants name.
    enums: tuple[NativeEnum, ...] = ()
