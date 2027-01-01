import dataclasses


# The map point the app already uses, which PolyGlue never generates.
@dataclasses.dataclass(frozen=True, slots=True)
class GeoPoint:
    latitude: float
    longitude: float
