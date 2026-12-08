import dataclasses


# The failure branch of an IDL Result, holding the business error the operation declares. It is a value, never an exception, so a runtime failure stays a PolyGlueError.
@dataclasses.dataclass(frozen=True, slots=True)
class Failure[E]:
    error: E
