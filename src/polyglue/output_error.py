from pathlib import Path

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


def output_error(code: str, path: Path, message: str) -> SemanticError:
    return SemanticError(code, message, SourceSpan(path.as_posix(), 1, 1, 1, 1, 0, 0))
