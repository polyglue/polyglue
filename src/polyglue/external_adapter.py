from dataclasses import dataclass


# The user-owned class or object whose two functions convert between a host type and its canonical representation.
@dataclass(frozen=True, slots=True)
class ExternalAdapter:
    type: str
    references: tuple[str, ...]
    to_representation: str
    from_representation: str
