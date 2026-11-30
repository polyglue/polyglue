from dataclasses import dataclass

from polyglue.annotation_validation import annotation_string
from polyglue.naming_policy import NamingPolicy
from polyglue.native_names import lower_names, valid_cpp_identifier
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata


# Every target generates the C header, so @c.name always applies. The C++ names are also the default public names of the managed targets, so @cpp.name and the C++ naming policy apply only to the C++ target.
@dataclass(frozen=True, slots=True)
class NativeNaming:
    policy: NamingPolicy
    target: str

    def names(self, metadata: SyntaxMetadata, name: str, span: SourceSpan, category: str | None, *, type_name: bool = False, c_prefixed: bool = False) -> tuple[str, str]:
        explicit_c = explicit_name(metadata, "c")
        explicit_cpp = explicit_name(metadata, "cpp") if self.target == "cpp" else None
        c_name = explicit_c or ""
        cpp_name = explicit_cpp or ""

        if explicit_c is None or (explicit_cpp is None and category is None):
            default_c, default_cpp = lower_names(name, span, type_name=type_name, c_prefixed=c_prefixed)
            c_name = explicit_c or default_c
            cpp_name = explicit_cpp or default_cpp

        if explicit_cpp is None and category is not None:
            cpp_name = self.public(category, name, span)

        return c_name, cpp_name

    def public(self, category: str, name: str, span: SourceSpan) -> str:
        public = self.policy.apply(category, name)

        if not valid_cpp_identifier(public):
            raise SemanticError("NATIVE_NAME", f"Name cannot be emitted as a public C++ identifier: {public}", span)

        return public


def explicit_name(metadata: SyntaxMetadata, namespace: str) -> str | None:
    for annotation in metadata.annotations:
        if annotation.name == (namespace, "name"):
            value = annotation_string(annotation)

            if not valid_cpp_identifier(value):
                raise SemanticError("NATIVE_NAME", f"@{namespace}.name must be a valid C and C++ identifier: {value}", annotation.span)

            return value

    return None
