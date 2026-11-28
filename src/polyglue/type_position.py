from enum import Enum, auto


class TypePosition(Enum):
    VALUE = auto()
    RETURN = auto()
    SYNC_PARAMETER = auto()
    RESULT_SUCCESS = auto()
    OPTIONAL_PAYLOAD = auto()
    ARRAY_ELEMENT = auto()
    KEY = auto()
    WEAK_TARGET = auto()
    GENERIC_ARGUMENT = auto()
