from dataclasses import dataclass

from polyglue.constant_body import ConstantBody
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata


# A constant that an interface groups under its name, such as Theme.Dark.
@dataclass(frozen=True, slots=True)
class InterfaceConstant:
    name: str
    metadata: SyntaxMetadata
    body: ConstantBody

    @property
    def span(self) -> SourceSpan:
        return self.metadata.span
