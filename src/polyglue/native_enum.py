from dataclasses import dataclass

from polyglue.native_enum_member import NativeEnumMember
from polyglue.native_type import NativeType


@dataclass(frozen=True, slots=True)
class NativeEnum:
    type: NativeType
    members: tuple[NativeEnumMember, ...]
    flags: bool
    known_mask: int
