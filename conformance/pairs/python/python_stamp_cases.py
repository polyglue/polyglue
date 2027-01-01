import datetime
import uuid

from pairs.access import Access
from pairs.badge import Badge
from pairs.level import Level

EPOCH = datetime.datetime(1970, 1, 1, tzinfo=datetime.UTC)


# The dates, times, identifiers, enums and flags of Python.
class PythonStampCases:
    DATES = (("time-uuid.date.calendar", datetime.date(2024, 2, 29)), ("time-uuid.date.timezone-independence", datetime.date(9999, 12, 31)))
    TIMES = (("time-uuid.time.time-of-day", datetime.time(9, 30)), ("time-uuid.time.end-of-day", datetime.time(23, 59, 59, 999_999)))
    TIMESTAMPS = (("time-uuid.timestamp.utc-instant", EPOCH + datetime.timedelta(seconds=1_000_000_000)), ("time-uuid.timestamp.precision", EPOCH - datetime.timedelta(milliseconds=1)))
    DURATIONS = (("time-uuid.duration.precision", datetime.timedelta(hours=48, microseconds=1)), ("time-uuid.duration.negative", datetime.timedelta(seconds=-1.5, microseconds=-1)))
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
