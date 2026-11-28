from dataclasses import dataclass

from polyglue.source_span import SourceSpan


@dataclass(frozen=True, slots=True)
class ImportBinding:
    identity: tuple[str, ...]
    is_module: bool
    span: SourceSpan
