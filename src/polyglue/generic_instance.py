from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class GenericInstance:
    name: str
    definition: tuple[str, ...]
    owner: tuple[str, ...]
    explicit: bool
    span: SourceSpan
