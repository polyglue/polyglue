from dataclasses import dataclass

from polyglue.callable_signature import CallableSignature
from polyglue.constant_body import ConstantBody
from polyglue.declaration_kind import DeclarationKind
from polyglue.enum_body import EnumBody
from polyglue.external_body import ExternalBody
from polyglue.interface_body import InterfaceBody
from polyglue.record_body import RecordBody
from polyglue.source_span import SourceSpan
from polyglue.specialization_body import SpecializationBody
from polyglue.syntax_metadata import SyntaxMetadata
from polyglue.variant_body import VariantBody


@dataclass(frozen=True, slots=True)
class Declaration:
    name: str
    kind: DeclarationKind
    public: bool
    metadata: SyntaxMetadata
    body: RecordBody | EnumBody | VariantBody | InterfaceBody | CallableSignature | ConstantBody | SpecializationBody | ExternalBody

    @property
    def span(self) -> SourceSpan:
        return self.metadata.span
