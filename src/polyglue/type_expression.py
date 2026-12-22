from dataclasses import dataclass, field

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class TypeExpression:
    name: tuple[str, ...]
    builtin: bool
    arguments: "tuple[TypeExpression, ...]"
    span: SourceSpan
    # The external type the IDL named here, when this expression is its canonical representation. Two expressions that differ only here are the same type.
    external: tuple[str, ...] = field(default=(), compare=False)
