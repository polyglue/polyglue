import enum
import warnings
from collections.abc import Callable
from typing import Any


# Marks a generated class as deprecated on every supported Python version. It records the message in __deprecated__ and warns when an object is made, as PEP 702 does. The warning lives in __new__, so every __init__ of a class with several bases still runs. Enum members are created once at import, so an enum only carries the mark.
def deprecated[T: type](message: str) -> Callable[[T], T]:
    def mark(cls: T) -> T:
        marked: Any = cls
        marked.__deprecated__ = message

        if issubclass(cls, enum.Enum):
            return cls

        def construct(owner: Any, *args: object, **kwargs: object) -> object:
            warnings.warn(message, DeprecationWarning, stacklevel=2)
            inherited = super(marked, owner).__new__

            if inherited is not object.__new__:
                return inherited(owner, *args, **kwargs)

            if owner.__init__ is object.__init__ and (args or kwargs):
                raise TypeError(f"{owner.__name__}() takes no arguments")

            return inherited(owner)

        marked.__new__ = staticmethod(construct)
        return cls

    return mark
