from dataclasses import dataclass

from polyglue.source_span import SourceSpan


# A problem in the IDL that never stops the analysis. The catalog registers its code with the severity warning.
@dataclass(frozen=True, slots=True)
class SourceWarning:
    code: str
    message: str
    module: tuple[str, ...]
    span: SourceSpan
