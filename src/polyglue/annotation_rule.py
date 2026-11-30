from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class AnnotationRule:
    placements: frozenset[str]
    arguments: str
    # The generation targets that render the annotation. An empty set means every target.
    targets: frozenset[str] = frozenset()
    values: frozenset[str] = frozenset()
