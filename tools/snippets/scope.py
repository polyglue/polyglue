from dataclasses import dataclass, field

from snippets.code_context import CodeContext


@dataclass(frozen=True, slots=True)
class Scope:
    """The context of a whole page or of one section."""

    module: str | None = None
    targets: dict[str, dict] = field(default_factory=dict)
    modules: dict[str, dict] = field(default_factory=dict)
    # Declarations the page does not show, written here or taken from the IDL files of examples.
    idl: str = ""
    idl_files: list[str] = field(default_factory=list)
    # The descriptors of the external types of the module, and for each target the files and folders with the host types and adapters of the app.
    external_types: list[str] = field(default_factory=list)
    hosts: dict[str, list[str]] = field(default_factory=dict)
    code: dict[str, CodeContext] = field(default_factory=dict)
