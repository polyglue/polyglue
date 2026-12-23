import dataclasses


# The app's own film, which knows nothing of PolyGlue.
@dataclasses.dataclass(frozen=True)
class Film:
    grains: bytes
