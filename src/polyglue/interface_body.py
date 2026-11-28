from dataclasses import dataclass

from polyglue.callable_signature import CallableSignature
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class InterfaceBody:
    base: TypeExpression | None
    methods: tuple[CallableSignature, ...]
