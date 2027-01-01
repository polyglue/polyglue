from dataclasses import dataclass

from lark import Token, Tree


@dataclass(frozen=True, slots=True)
class SourceSpan:
    source_name: str
    line: int
    column: int
    end_line: int
    end_column: int
    start_offset: int
    end_offset: int

    @classmethod
    def from_tree(cls, source_name: str, tree: Tree) -> "SourceSpan":
        meta = tree.meta
        return cls(source_name, meta.line, meta.column, meta.end_line, meta.end_column, meta.start_pos, meta.end_pos)

    @classmethod
    def from_token(cls, source_name: str, token: Token) -> "SourceSpan":
        return cls(source_name, token.line, token.column, token.end_line, token.end_column, token.start_pos, token.end_pos)
