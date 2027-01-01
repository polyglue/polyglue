from dataclasses import dataclass

from polyglue.field_declaration import FieldDeclaration
from polyglue.generic_parameter import GenericParameter


@dataclass(frozen=True, slots=True)
class RecordBody:
    parameters: tuple[GenericParameter, ...]
    fields: tuple[FieldDeclaration, ...]
