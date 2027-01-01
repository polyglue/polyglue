from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class ScalarValue:
    identity: tuple[str, ...]
    optional: bool
    payload: int | bool | bytes | None
