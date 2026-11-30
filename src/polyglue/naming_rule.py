from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class NamingRule:
    case: str | None = None
    prefix: str | None = None
    suffix: str | None = None
