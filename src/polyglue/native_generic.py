from dataclasses import dataclass

from polyglue.native_field import NativeField


# A generic record a module defines: its C++ name, its parameters and its fields, whose types can name a parameter.
@dataclass(frozen=True, slots=True)
class NativeGeneric:
    c_name: str
    cpp_name: str
    parameters: tuple[str, ...]
    fields: tuple[NativeField, ...]
