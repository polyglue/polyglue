import re
from datetime import date

from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.scalar_literal import parse_scalar_literal
from polyglue.semantic_error import SemanticError

TEMPORAL_TYPES = frozenset({"date", "time", "timestamp", "duration"})
FORMS = {"date": "a date such as 2026-12-24", "time": "a time of day such as 09:30 or 09:30:15.25 with at most six decimals", "timestamp": "a UTC time such as 2026-12-24T09:30:00Z with at most six decimals", "duration": "a duration such as PT1H30M or PT0.25S with at most nine decimals"}
DATE = re.compile(r"([0-9]{4})-([0-9]{2})-([0-9]{2})")
TIME = re.compile(r"([01][0-9]|2[0-3]):([0-5][0-9])(?::([0-5][0-9])(?:\.([0-9]{1,6}))?)?")
TIMESTAMP = re.compile(r"([0-9]{4}-[0-9]{2}-[0-9]{2})T([01][0-9]|2[0-3]):([0-5][0-9]):([0-5][0-9])(?:\.([0-9]{1,6}))?Z")
# Days are left out, because a calendar day is not always 24 hours. The digits are bounded, and the range check below decides the rest.
DURATION = re.compile(r"(-?)PT(?=[0-9])(?:([0-9]{1,19})H)?(?:([0-9]{1,19})M)?(?:([0-9]{1,19})(?:\.([0-9]{1,9}))?S)?")
EPOCH = date(1970, 1, 1).toordinal()


# The canonical value of a date, time, timestamp or duration literal: days, microseconds or nanoseconds since the epoch, midnight or zero, computed with exact integers.
def parse_temporal_literal(name: str, literal: LiteralExpression) -> int:
    if literal.kind != LiteralKind.STRING:
        raise SemanticError("INVALID_LITERAL_TYPE", f"A {name} literal is a string with {FORMS[name]}", literal.span)

    text = parse_scalar_literal("string", literal)
    assert isinstance(text, bytes)
    value = {"date": date_days, "time": time_microseconds, "timestamp": timestamp_microseconds, "duration": duration_nanoseconds}[name](text.decode("utf-8"))

    if value is None:
        raise SemanticError("INVALID_TEMPORAL_LITERAL", f"Expected {FORMS[name]}", literal.span)

    return value


def date_days(text: str) -> int | None:
    found = DATE.fullmatch(text)

    if found is None:
        return None

    try:
        return date(*(int(part) for part in found.groups())).toordinal() - EPOCH
    except ValueError:
        return None


def time_microseconds(text: str) -> int | None:
    found = TIME.fullmatch(text)

    if found is None:
        return None

    hour, minute, second = (int(found[index] or 0) for index in (1, 2, 3))
    return ((hour * 60 + minute) * 60 + second) * 1_000_000 + int((found[4] or "").ljust(6, "0"))


def timestamp_microseconds(text: str) -> int | None:
    found = TIMESTAMP.fullmatch(text)

    if found is None or (days := date_days(found[1])) is None:
        return None

    seconds = ((days * 24 + int(found[2])) * 60 + int(found[3])) * 60 + int(found[4])
    return seconds * 1_000_000 + int((found[5] or "").ljust(6, "0"))


def duration_nanoseconds(text: str) -> int | None:
    found = DURATION.fullmatch(text)

    if found is None:
        return None

    hours, minutes, seconds = (int(found[index] or 0) for index in (2, 3, 4))
    length = ((hours * 60 + minutes) * 60 + seconds) * 1_000_000_000 + int((found[5] or "").ljust(9, "0"))
    value = -length if found[1] else length
    return value if -(1 << 63) <= value < 1 << 63 else None
