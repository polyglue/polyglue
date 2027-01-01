from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class NativeEnumMember:
    logical_name: str
    c_name: str
    cpp_name: str
    value: int
