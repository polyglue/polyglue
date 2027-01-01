import dataclasses


# The success branch of an IDL Result, holding its value. A Result<void, E> succeeds with Success(None).
@dataclasses.dataclass(frozen=True, slots=True)
class Success[T]:
    value: T
