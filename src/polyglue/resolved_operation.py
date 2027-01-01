from dataclasses import dataclass

from polyglue.source_span import SourceSpan
from polyglue.source_type_key import SourceTypeKey


@dataclass(frozen=True, slots=True)
class ResolvedOperation:
    declaring: tuple[str, ...]
    name: str
    static: bool
    arguments: tuple[SourceTypeKey, ...]
    result: SourceTypeKey
    asynchronous: bool
    span: SourceSpan
