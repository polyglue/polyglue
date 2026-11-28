from dataclasses import dataclass

from lark import Tree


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
    def from_tree(cls, source_name: str, tree: Tree) -> 'SourceSpan':
        meta = tree.meta
        return cls(source_name, meta.line, meta.column, meta.end_line, meta.end_column, meta.start_pos, meta.end_pos)
