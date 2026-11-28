from dataclasses import dataclass

from polyglue.syntax_metadata import SyntaxMetadata


@dataclass(frozen=True, slots=True)
class EnumMember:
    name: str
    integer_token: str
    metadata: SyntaxMetadata
