from dataclasses import dataclass

from polyglue.parameter import Parameter
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.type_expression import TypeExpression


@dataclass(frozen=True, slots=True)
class CallableSignature:
    name: str
    parameters: tuple[Parameter, ...]
    return_type: TypeExpression
    static: bool
    asynchronous: bool
    metadata: SyntaxMetadata
