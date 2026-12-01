from dataclasses import dataclass


# The documentation and deprecation of a declaration or member, rendered in each target's own comment and attribute syntax.
@dataclass(frozen=True, slots=True)
class NativeNote:
    documentation: tuple[str, ...]
    deprecated: str | None = None
