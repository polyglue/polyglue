from dataclasses import dataclass

from polyglue.callable_signature import CallableSignature
from polyglue.implementation_marker import ImplementationMarker
from polyglue.interface_constant import InterfaceConstant
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class InterfaceBody:
    base: TypeExpression | None
    methods: tuple[CallableSignature, ...]
    implementations: tuple[ImplementationMarker, ...] = ()
    constants: tuple[InterfaceConstant, ...] = ()
