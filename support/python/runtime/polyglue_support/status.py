from enum import IntEnum


# Every status of the C ABI, with the same code. A code outside this range reaches Python as INTERNAL_ERROR.
class PolyGlueStatus(IntEnum):
    OK = 0
    INVALID_ARGUMENT = 1
    INVALID_DESCRIPTOR = 2
    INVALID_ORIGIN = 3
    STALE_HANDLE = 4
    WRONG_HANDLE_KIND = 5
    INCOMPATIBLE_CONTRACT = 6
    INCOMPATIBLE_ABI = 7
    CLOSED_CONTEXT = 8
    INVALID_STATE = 9
    RESOURCE_EXHAUSTED = 10
    DRAIN_PENDING = 11
    INTERNAL_ERROR = 12
    PROVIDER_FAILED = 13
    CANCELLED = 14
    HOST_LOST = 15
    NOT_READY = 16
    SCHEDULER_REJECTED = 17
    CLOSED_ATTACHMENT = 18
    MISSING_SERVICE = 19
    MISSING_STATIC_BINDING = 20
    DUPLICATE_STATIC_BINDING = 21
    UNSUPPORTED_CAPABILITY = 22
    UNAVAILABLE_PLATFORM = 23
    WRONG_EXECUTOR = 24
    UNSUPPORTED_SYNC = 25
    REENTRANT_WAIT = 26
    CONVERSION_FAILED = 27
    PRECISION_LOSS = 28
    DEADLINE_EXCEEDED = 29
    MISSING_BINARY = 30

    @classmethod
    def of(cls, code: int) -> "PolyGlueStatus":
        try:
            return cls(code)
        except ValueError:
            return cls.INTERNAL_ERROR
