from dataclasses import dataclass

from polyglue.scalar_value import ScalarValue

type SourceValue = ScalarValue | CollectionValue


@dataclass(frozen=True, slots=True)
class CollectionValue:
    kind: str
    optional: bool
    payload: tuple[SourceValue, ...] | tuple[tuple[SourceValue, SourceValue], ...] | None
