import dataclasses


# The distance in meters the app already uses, which PolyGlue never generates.
@dataclasses.dataclass(frozen=True, slots=True)
class Distance:
    meters: float
