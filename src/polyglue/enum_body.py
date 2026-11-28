from dataclasses import dataclass

from polyglue.enum_member import EnumMember


@dataclass(frozen=True, slots=True)
class EnumBody:
    members: tuple[EnumMember, ...]
