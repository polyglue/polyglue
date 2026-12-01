import enum
import functools
import warnings
from collections.abc import Callable


# Marks a generated class as deprecated on every supported Python version. It records the message in __deprecated__, as PEP 702 does, and warns when a record or interface is constructed. Enum members are created once at import, so an enum only carries the mark.
def deprecated[T: type](message: str) -> Callable[[T], T]:
    def mark(cls: T) -> T:
        cls.__deprecated__ = message

        if issubclass(cls, enum.Enum):
            return cls

        construct = cls.__init__

        @functools.wraps(construct)
        def warn(self: object, *args: object, **kwargs: object) -> None:
            warnings.warn(message, DeprecationWarning, stacklevel=2)
            construct(self, *args, **kwargs)

        cls.__init__ = warn
        return cls

    return mark
