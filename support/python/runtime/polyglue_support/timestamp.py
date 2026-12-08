import dataclasses
import datetime

INT64_MIN = -(1 << 63)
INT64_MAX = (1 << 63) - 1
EPOCH = datetime.datetime(1970, 1, 1, tzinfo=datetime.UTC)


# An exact UTC instant, counted in microseconds since 1970-01-01T00:00:00Z without leap seconds. Its range is wider than datetime's years 1 to 9999, so it converts to a datetime only when the instant fits.
@dataclasses.dataclass(frozen=True, slots=True, order=True)
class PolyGlueTimestamp:
    microseconds: int

    def __post_init__(self) -> None:
        if not isinstance(self.microseconds, int) or isinstance(self.microseconds, bool):
            raise TypeError(f"Expected int, got {type(self.microseconds).__name__}")

        if not INT64_MIN <= self.microseconds <= INT64_MAX:
            raise ValueError(f"{self.microseconds} microseconds is outside the signed 64-bit range")

    # An aware datetime is normalized to the same instant. A naive one has no instant, so it is rejected instead of being read in the host time zone.
    @staticmethod
    def from_datetime(value: datetime.datetime) -> "PolyGlueTimestamp":
        if not isinstance(value, datetime.datetime):
            raise TypeError(f"Expected datetime, got {type(value).__name__}")

        if value.utcoffset() is None:
            raise ValueError("A naive datetime has no time zone, so it is not an instant")

        elapsed = value - EPOCH
        return PolyGlueTimestamp((elapsed.days * 86_400 + elapsed.seconds) * 1_000_000 + elapsed.microseconds)

    # The datetime in UTC, which raises OverflowError when the instant is outside the years 1 to 9999.
    def to_datetime(self) -> datetime.datetime:
        return EPOCH + datetime.timedelta(microseconds=self.microseconds)
