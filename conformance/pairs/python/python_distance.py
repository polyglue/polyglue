from dataclasses import dataclass


# The distance in meters that Python already has.
@dataclass(frozen=True, slots=True)
class PythonDistance:
    meters: float
