from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


# Generated file names carry no category words, so two declarations, or a declaration and a fixed file, could name one file. A case-insensitive file system also merges names that differ only in case.
def add_output_file(files: dict[str, bytes], name: str, contents: str, span: SourceSpan) -> None:
    folded = name.casefold()

    if any(existing.casefold() == folded for existing in files):
        raise SemanticError("NATIVE_NAME", f"Two generated files share the name {name}. Rename one of the declarations or set @c.name.", span)

    files[name] = contents.encode("utf-8")
