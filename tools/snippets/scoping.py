from enum import Enum


class Scoping(Enum):
    """How the top-level code of a language shares its names."""

    # A nested scope may declare a name again, and a class never sees a local variable.
    NESTED = "nested"
    # As above, but a nested scope cannot declare a name again.
    UNIQUE = "unique"
    # Declarations and statements share one scope.
    SCRIPT = "script"
