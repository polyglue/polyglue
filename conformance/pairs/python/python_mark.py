from dataclasses import dataclass


# The mark that Python already has.
@dataclass(frozen=True, slots=True)
class PythonMark:
    label: str
    weight: float
