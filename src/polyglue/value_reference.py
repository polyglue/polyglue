from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class ValueReference:
    declaration: tuple[str, ...]
    member: str | None = None
