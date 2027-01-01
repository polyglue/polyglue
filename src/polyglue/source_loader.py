from collections.abc import Iterable, Mapping
from pathlib import Path

from lark import UnexpectedInput, UnexpectedToken

from polyglue.idl_token_error import IdlTokenError
from polyglue.semantic_error import SemanticError
from polyglue.source_parser import parse_source
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit


def load_source_units(sources: Mapping[tuple[str, ...], Iterable[Path]], *, max_file_bytes: int = 16 * 1024 * 1024, max_total_bytes: int = 256 * 1024 * 1024, max_depth: int = 256, chains: Mapping[tuple[str, ...], str] | None = None) -> tuple[SourceUnit, ...]:
    limits = (max_file_bytes, max_total_bytes, max_depth)
    if any(type(limit) is not int or limit <= 0 for limit in limits):
        raise ValueError("Source limits must be positive")

    canonical_paths: dict[Path, tuple[str, ...]] = {}

    for module_name in sorted(sources):
        for path in sources[module_name]:
            try:
                canonical_path = path.resolve(strict=True)
            except (OSError, RuntimeError) as error:
                span = file_span(path)
                raise SemanticError("SOURCE_PATH", f"Cannot resolve source path: {path}", span) from error

            previous = canonical_paths.get(canonical_path)

            if previous is not None and previous != module_name:
                span = file_span(canonical_path)
                raise SemanticError("SOURCE_OWNER_CONFLICT", f"Source file belongs to multiple modules: {canonical_path}", span)

            canonical_paths[canonical_path] = module_name

    units = []
    remaining = max_total_bytes

    for path in sorted(canonical_paths, key=lambda value: value.as_posix()):
        module_name = canonical_paths[path]
        chain = f" (module chain: {chains[module_name]})" if chains else ""
        span = file_span(path)
        if not path.is_file():
            raise SemanticError("SOURCE_PATH", f"Source path is not a regular file: {path}", span)

        limit = min(max_file_bytes, remaining)

        try:
            with path.open("rb") as stream:
                raw = stream.read(limit + 1)
        except OSError as error:
            raise SemanticError("SOURCE_READ", f"Cannot read source file: {path}", span) from error

        if len(raw) > max_file_bytes:
            raise SemanticError("SOURCE_FILE_LIMIT", f"Source file exceeds the byte limit: {path}{chain}", span)

        if len(raw) > remaining:
            raise SemanticError("SOURCE_TOTAL_LIMIT", f"Cumulative source byte limit exceeded: {path}{chain}", span)

        remaining -= len(raw)

        try:
            source = raw.decode("utf-8", errors="strict")
        except UnicodeDecodeError as error:
            raise SemanticError("SOURCE_ENCODING", f"Source file is not valid UTF-8: {path}", span) from error

        try:
            unit = parse_source(source, path.as_posix(), module_name, max_bytes=max_file_bytes, max_depth=max_depth)
        except UnexpectedInput as error:
            line, column, offset = error.line, error.column, error.pos_in_stream

            if isinstance(error, UnexpectedToken) and error.token.type == "$END":
                line = source.count("\n") + 1
                column = len(source.rsplit("\n", 1)[-1]) + 1
                offset = len(source)

            location = SourceSpan(path.as_posix(), line, column, line, column, offset, offset)
            # A built-in type where only a name fits, such as record duration.
            named = isinstance(error, UnexpectedToken) and error.token.type == "BUILTIN" and "IDENTIFIER" in error.expected
            message = f"{error.token} is a built-in type, so no declaration can have this name" if named else "Invalid IDL syntax"
            raise SemanticError("IDL_SYNTAX", message, location) from error
        except IdlTokenError as error:
            raise SemanticError("IDL_LITERAL_OR_LIMIT", f"{error}{chain}", SourceSpan.from_token(path.as_posix(), error.token)) from error

        units.append(unit)

    return tuple(units)


def file_span(path: Path) -> SourceSpan:
    return SourceSpan(path.as_posix(), 1, 1, 1, 1, 0, 0)
