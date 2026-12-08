import dataclasses
import datetime

INT64_MIN = -(1 << 63)
INT64_MAX = (1 << 63) - 1


# A signed elapsed time in exact nanoseconds. A timedelta stops at microseconds, so the duration converts to one only when no nanoseconds would be lost.
@dataclasses.dataclass(frozen=True, slots=True, order=True)
class PolyGlueDuration:
    nanoseconds: int

    def __post_init__(self) -> None:
        if not isinstance(self.nanoseconds, int) or isinstance(self.nanoseconds, bool):
            raise TypeError(f"Expected int, got {type(self.nanoseconds).__name__}")

        if not INT64_MIN <= self.nanoseconds <= INT64_MAX:
            raise ValueError(f"{self.nanoseconds} nanoseconds is outside the signed 64-bit range")

    @staticmethod
    def from_timedelta(value: datetime.timedelta) -> "PolyGlueDuration":
        if not isinstance(value, datetime.timedelta):
            raise TypeError(f"Expected timedelta, got {type(value).__name__}")

        return PolyGlueDuration(((value.days * 86_400 + value.seconds) * 1_000_000 + value.microseconds) * 1_000)

    # The timedelta of this length, which raises ValueError when it is not a whole number of microseconds, because a timedelta would round it.
    def to_timedelta(self) -> datetime.timedelta:
        if self.nanoseconds % 1_000 != 0:
            raise ValueError(f"{self.nanoseconds} nanoseconds is not a whole number of microseconds")

        return datetime.timedelta(microseconds=self.nanoseconds // 1_000)
