from collections.abc import Iterable
from glob import has_magic
from pathlib import Path

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

DEFAULT_SOURCES = ("idl/**/*.idl",)


def discover_sources(manifest: Path, sources: Iterable[str] = DEFAULT_SOURCES, *, excludes: Iterable[str] = ()) -> tuple[Path, ...]:
    span = SourceSpan(manifest.as_posix(), 1, 1, 1, 1, 0, 0)
    try:
        canonical_manifest = manifest.resolve(strict=True)
    except (OSError, RuntimeError) as error:
        raise SemanticError("SOURCE_PATH", f"Cannot resolve module manifest: {manifest}", span) from error

    if not canonical_manifest.is_file():
        raise SemanticError("SOURCE_PATH", f"Module manifest is not a regular file: {manifest}", span)

    root = canonical_manifest.parent
    selected = expand_paths(root, sources, span, required=True)
    excluded = expand_paths(root, excludes, span, required=False)
    return tuple(sorted(selected - excluded, key=lambda path: path.as_posix()))


def expand_paths(root: Path, patterns: Iterable[str], span: SourceSpan, *, required: bool) -> set[Path]:
    result: set[Path] = set()

    for pattern in patterns:
        if not isinstance(pattern, str) or not pattern or "\x00" in pattern:
            raise SemanticError("SOURCE_PATTERN", "Source patterns must be nonempty path strings", span)

        # Python versions read a ** beside other characters differently, so it stands alone in its folder level.
        if any("**" in part and part != "**" for part in Path(pattern).parts):
            raise SemanticError("SOURCE_PATTERN", f"Write ** as a whole folder level, such as idl/**/*.idl: {pattern}", span)

        path = root / pattern
        try:
            if has_magic(pattern):
                glob_path = Path(pattern)
                base = Path(glob_path.anchor) if glob_path.is_absolute() else root
                relative = glob_path.relative_to(base) if glob_path.is_absolute() else glob_path
                # A ** pattern never descends into a symlinked folder, which is the behavior of every supported Python version without extra arguments.
                found = {candidate.resolve(strict=True) for candidate in base.glob(relative.as_posix(), case_sensitive=True) if candidate.suffix == ".idl" and candidate.is_file()}

                # A module without declarations only groups its dependencies, so the default pattern may match nothing. A pattern someone wrote names files they expect.
                if required and not found and pattern not in DEFAULT_SOURCES:
                    raise SemanticError("SOURCE_PATTERN", f"No .idl file matches the source pattern: {pattern}", span)

                result |= found
                continue

            if not required and not path.exists():
                continue

            canonical = path.resolve(strict=True)
            if not canonical.is_file() or path.suffix != ".idl":
                raise SemanticError("SOURCE_PATH", f"Not an IDL source file: {path}", span)

            result.add(canonical)
        except (OSError, RuntimeError) as error:
            raise SemanticError("SOURCE_PATH", f"Cannot resolve source pattern: {pattern}", span) from error

    return result
