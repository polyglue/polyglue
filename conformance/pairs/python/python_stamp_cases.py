import datetime
import uuid

from pairs.api import Access, Badge, Level
from polyglue_support.duration import PolyGlueDuration
from polyglue_support.timestamp import PolyGlueTimestamp

HOUR = 3_600_000_000_000


# The dates, times, identifiers, enums and flags of Python.
class PythonStampCases:
    DATES = (("time-uuid.date.calendar", datetime.date(2024, 2, 29)), ("time-uuid.date.timezone-independence", datetime.date(9999, 12, 31)))
    TIMESTAMPS = (("time-uuid.timestamp.utc-instant", PolyGlueTimestamp(1_000_000_000_000_000)), ("time-uuid.timestamp.precision", PolyGlueTimestamp(-1)))
    DURATIONS = (("time-uuid.duration.precision", PolyGlueDuration(48 * HOUR + 1)), ("time-uuid.duration.negative", PolyGlueDuration(-1_500_000_001)))
    UUIDS = (("", uuid.UUID("ffeeddcc-bbaa-4988-8766-554433221100")), ("time-uuid.uuid.canonical-bytes", uuid.UUID("00112233-4455-4677-8899-aabbccddeeff")))
    LEVELS = (("", Level.LOW), ("", Level.MIDDLE), ("named-types.enum.members", Level.HIGH))
    ACCESSES = (("", Access(0)), ("", Access.BACK), ("named-types.flags.combined", Access.FRONT | Access.ROOF))
    BADGES = (("", Badge(Level.LOW, Access.FRONT | Access.ROOF)), ("", Badge(Level.HIGH, Access(0))))

    # Python cannot build these values, so each of them raises ValueError.
    @staticmethod
    def distant_date() -> datetime.date:
        return datetime.date(10_000, 1, 1)

    @staticmethod
    def unknown_level() -> Level:
        return Level(99)

    @staticmethod
    def unknown_access() -> Access:
        return Access(4)
