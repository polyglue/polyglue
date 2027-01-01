from polyglue.diagnostic import Diagnostic
from polyglue.diagnostic_catalog import diagnostic
from polyglue.source_span import SourceSpan


class SemanticError(ValueError):
    def __init__(self, code: str, message: str, span: SourceSpan, related: tuple[SourceSpan, ...] = ()) -> None:
        super().__init__(message)
        self.diagnostic: Diagnostic = diagnostic(code)
        self.code = code
        self.span = span
        self.related = related
