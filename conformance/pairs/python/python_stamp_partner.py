import datetime
import uuid
from collections.abc import Sequence

from pairs.api import Access, Badge, Level, StampPartner
from polyglue_support.duration import PolyGlueDuration
from polyglue_support.timestamp import PolyGlueTimestamp
from python_cases import PythonCases
from python_stamp_cases import PythonStampCases


# The partner that Python implements for dates, times, identifiers, enums and flags.
class PythonStampPartner(StampPartner):
    def next_date(self, value: datetime.date) -> datetime.date:
        return PythonCases.follow(PythonStampCases.DATES, value)

    def next_timestamp(self, value: PolyGlueTimestamp) -> PolyGlueTimestamp:
        return PythonCases.follow(PythonStampCases.TIMESTAMPS, value)

    def next_duration(self, value: PolyGlueDuration) -> PolyGlueDuration:
        return PythonCases.follow(PythonStampCases.DURATIONS, value)

    def next_uuid(self, value: uuid.UUID) -> uuid.UUID:
        return PythonCases.follow(PythonStampCases.UUIDS, value)

    def next_level(self, value: Level) -> Level:
        return PythonCases.follow(PythonStampCases.LEVELS, value)

    def next_access(self, value: Access) -> Access:
        return PythonCases.follow(PythonStampCases.ACCESSES, value)

    def next_badge(self, value: Badge) -> Badge:
        return PythonCases.follow(PythonStampCases.BADGES, value)

    def reversed_badges(self, value: Sequence[Badge]) -> Sequence[Badge]:
        return value[::-1]

    def echo_date(self, value: datetime.date) -> datetime.date:
        return value

    def echo_timestamp(self, value: PolyGlueTimestamp) -> PolyGlueTimestamp:
        return value

    def echo_duration(self, value: PolyGlueDuration) -> PolyGlueDuration:
        return value

    def echo_uuid(self, value: uuid.UUID) -> uuid.UUID:
        return value

    def echo_level(self, value: Level) -> Level:
        return value

    def echo_access(self, value: Access) -> Access:
        return value

    def distant_date(self) -> datetime.date:
        return PythonStampCases.distant_date()

    def unknown_level(self) -> Level:
        return PythonStampCases.unknown_level()

    def unknown_access(self) -> Access:
        return PythonStampCases.unknown_access()
