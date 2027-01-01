from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.native_defaults import dart_temporal, wasm_temporal
from polyglue.semantic_error import SemanticError

RESERVATION = """
private const Opening: date = "2028-02-29";
record Reservation {
    guest: string;
    day: date = Opening;
    door: time = "09:30:15.25";
    midnight: time = "00:00";
    at: timestamp = "1969-12-31T23:59:59.999999Z";
    stay: duration = "PT1H30M";
    photo: bytes = [0, 127, 255];
    checkout: optional<timestamp> = "9999-12-31T23:59:59.999999Z";
    longest: optional<duration> = "-PT9223372036.854775808S";
    oldest: timestamp = "0001-01-01T00:00:00Z";
    stamp: optional<bytes> = [];
}
interface Desk { book(value: Reservation): Reservation; }
"""
# The exact text each target writes for the day, the instants, the durations and the bytes of the record above.
DEFAULTS = {
    "cpp": [
        "std::chrono::year_month_day day = std::chrono::year(2028) / 2 / 29;",
        "door = std::chrono::hours(9) + std::chrono::minutes(30) + std::chrono::seconds(15) + std::chrono::microseconds(250000);",
        "midnight = std::chrono::microseconds(0);",
        "at = std::chrono::sys_time<std::chrono::microseconds>(std::chrono::microseconds(-1));",
        "stay = std::chrono::nanoseconds(5400000000000);",
        "std::vector<std::uint8_t> photo = {0x00, 0x7f, 0xff};",
        "std::optional<std::chrono::nanoseconds> longest = std::chrono::nanoseconds(INT64_MIN);",
        "stamp = std::vector<std::uint8_t>{};",
    ],
    "swift": [
        "door: DateComponents = DateComponents(hour: 9, minute: 30, second: 15, nanosecond: 250000000)",
        "day: DateComponents = DateComponents(year: 2028, month: 2, day: 29)",
        "at: Date = Date(timeIntervalSinceReferenceDate: -978307200.000001)",
        "stay: TimeInterval = 5400.0",
        "Data([0x00, 0x7f, 0xff])",
        "longest: TimeInterval? = -9223372036.854776",
        "stamp: Data? = Data([])",
    ],
    "objc": [
        "polyglue::objc::Times::date(std::chrono::sys_days(std::chrono::days(INT64_C(21243))))",
        "polyglue::objc::Times::time(std::chrono::microseconds(INT64_C(34215250000)))",
        "polyglue::objc::Times::timestamp(polyglue::objc::Times::Timestamp(std::chrono::microseconds((INT64_C(-1)))))",
        "stay:polyglue::objc::Times::duration(std::chrono::nanoseconds(INT64_C(5400000000000)))",
        '[NSData dataWithBytes:"\\x00\\x7f\\xff" length:3]',
        "longest:@(polyglue::objc::Times::duration(std::chrono::nanoseconds(INT64_MIN)))",
        '[NSData dataWithBytes:"" length:0]',
    ],
    "kotlin": ["LocalTime.ofNanoOfDay(34215250000000L)", "LocalDate.of(2028, 2, 29)", "Instant.ofEpochSecond(-1L, 999999000L)", "Duration.ofNanos(5400000000000L)", "byteArrayOf(0, 127, -1)", "Duration.ofNanos(Long.MIN_VALUE)", "byteArrayOf()"],
    "java": ["LocalTime.ofNanoOfDay(34215250000000L)", "LocalDate.of(2028, 2, 29)", "Instant.ofEpochSecond(-1L, 999999000L)", "Duration.ofNanos(5400000000000L)", "new byte[] {0, 127, -1}", "Duration.ofNanos(Long.MIN_VALUE)", "new byte[] {}"],
    "dart": [
        "DateTime.utc(2028, 2, 29)",
        "this.door = const Duration(seconds: 34215, microseconds: 250000)",
        "DateTime.utc(1969, 12, 31, 23, 59, 59, 999, 999)",
        "this.stay = const Duration(seconds: 5400)",
        "Uint8List.fromList([0, 127, 255])",
        "this.longest = const Duration(seconds: -9223372037, microseconds: 145224)",
    ],
    "wasm": ['door = "09:30:15.250000"', 'day = "2028-02-29"', 'at = new Date("1969-12-31T23:59:59.999Z")', "stay = 5400000", "= Uint8Array.of(0, 127, 255)", "longest = -9223372036854.775", "= Uint8Array.of()"],
    "python": ["time(9, 30, 15, 250000)", "date(2028, 2, 29)", "datetime(1969, 12, 31, 23, 59, 59, 999999, tzinfo=UTC)", "timedelta(microseconds=5400000000)", 'photo: bytes = b"\\x00\\x7f\\xff"', "timedelta(microseconds=-9223372036854776)", 'stamp: bytes | None = b""'],
    "csharp": ["new TimeOnly(342152500000L)", "new DateOnly(2028, 2, 29)", "new DateTimeOffset(621355967999999990L, TimeSpan.Zero)", "new TimeSpan(54000000000L)", "[0, 127, 255]", "new TimeSpan(-92233720368547759L)", "[])"],
}


def project(root: Path, source: str) -> Compiler:
    root.mkdir(parents=True, exist_ok=True)
    (root / "module.yaml").write_text("module: {name: hotel}\nsources: [hotel.idl]\n", encoding="utf-8")
    (root / "hotel.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(root / "module.yaml")


def generated(root: Path) -> str:
    return "\n".join(path.read_text(encoding="utf-8") for path in sorted(root.rglob("*")) if path.is_file() and "reservation" in path.read_text(encoding="utf-8", errors="ignore").lower())


@pytest.mark.parametrize("target", DEFAULTS)
def test_temporal_and_bytes_defaults_keep_their_exact_value(tmp_path, target):
    project(tmp_path / "input", RESERVATION).generate(target, tmp_path / "out")
    output = generated(tmp_path / "out")

    assert [text for text in DEFAULTS[target] if text not in output] == []


@pytest.mark.parametrize(
    ("name", "text", "value"),
    [
        ("date", "0001-01-01", -719162),
        ("date", "9999-12-31", 2932896),
        ("time", "00:00", 0),
        ("time", "09:30:15", 34_215_000_000),
        ("time", "23:59:59.999999", 86_399_999_999),
        ("timestamp", "1970-01-01T00:00:00.5Z", 500_000),
        ("timestamp", "0001-01-01T00:00:00Z", -62_135_596_800_000_000),
        ("duration", "PT0S", 0),
        ("duration", "-PT0.000000001S", -1),
        ("duration", "PT2562047H47M16.854775807S", (1 << 63) - 1),
        ("duration", "PT90M", 5_400_000_000_000),
    ],
)
def test_temporal_literals_are_exact_at_their_limits(tmp_path, name, text, value):
    plan = project(tmp_path, f'record Slot {{ at: {name} = "{text}"; }} interface Desk {{ take(value: Slot): void; }}').validate("cpp")
    record = next(record for record in plan.records if record.type.cpp_name == "Slot")

    assert record.fields[0].default.payload == value


@pytest.mark.parametrize(
    ("name", "literal", "code"),
    [
        ("date", '"2027-02-29"', "INVALID_TEMPORAL_LITERAL"),
        ("date", '"0000-01-01"', "INVALID_TEMPORAL_LITERAL"),
        ("date", '"2028-2-9"', "INVALID_TEMPORAL_LITERAL"),
        ("date", "20000", "INVALID_LITERAL_TYPE"),
        ("time", '"24:00"', "INVALID_TEMPORAL_LITERAL"),
        ("time", '"9:30"', "INVALID_TEMPORAL_LITERAL"),
        ("time", '"09:30:15.1234567"', "INVALID_TEMPORAL_LITERAL"),
        ("time", "930", "INVALID_LITERAL_TYPE"),
        ("timestamp", '"2026-12-24T09:30:00"', "INVALID_TEMPORAL_LITERAL"),
        ("timestamp", '"2026-12-24T09:30:00+03:00"', "INVALID_TEMPORAL_LITERAL"),
        ("timestamp", '"2026-12-24T23:59:60Z"', "INVALID_TEMPORAL_LITERAL"),
        ("timestamp", '"2026-02-30T00:00:00Z"', "INVALID_TEMPORAL_LITERAL"),
        ("timestamp", '"2026-12-24T09:30:00.1234567Z"', "INVALID_TEMPORAL_LITERAL"),
        ("duration", '"PT"', "INVALID_TEMPORAL_LITERAL"),
        ("duration", '"P1D"', "INVALID_TEMPORAL_LITERAL"),
        ("duration", '"PT2562047H47M16.854775808S"', "INVALID_TEMPORAL_LITERAL"),
        ("duration", '"PT0.0000000001S"', "INVALID_TEMPORAL_LITERAL"),
    ],
)
def test_malformed_temporal_literals_are_rejected(tmp_path, name, literal, code):
    with pytest.raises(SemanticError) as failure:
        project(tmp_path, f"record Slot {{ at: {name} = {literal}; }} interface Desk {{ take(value: Slot): void; }}").validate("cpp")

    assert failure.value.code == code


# Many modules already have members named time, so the built-in type leaves the name free everywhere except for types.
def test_time_is_a_type_and_still_a_member_name(tmp_path):
    source = 'record Alarm { time: time = "07:30"; } interface Clock { next(time: time): Alarm; time(): int32; }'
    plan = project(tmp_path / "names", source).validate("cpp")

    assert [(field.cpp_name, field.type.c_name) for field in plan.records[0].fields] == [("time", "polyglue_time")]

    for declaration in ("enum time { A = 1 }", "record Box<time> { value: int32; }"):
        with pytest.raises(SemanticError, match="time is a built-in type, so no other type can have this name"):
            project(tmp_path / "type", declaration).validate("cpp")


# The literal is the value the support library decodes, so a Date drops what it has below a millisecond and a Duration of Dart what it has below a microsecond.
@pytest.mark.parametrize(
    ("kind", "payload", "javascript", "dart"),
    [
        ("date", -719162, '"0001-01-01"', "DateTime.utc(1, 1, 1)"),
        ("time", 0, '"00:00:00"', "Duration.zero"),
        ("time", 86_399_999_999, '"23:59:59.999999"', "Duration(seconds: 86399, microseconds: 999999)"),
        ("timestamp", 0, 'new Date("1970-01-01T00:00:00Z")', "DateTime.utc(1970, 1, 1)"),
        ("timestamp", 1_500, 'new Date("1970-01-01T00:00:00.001Z")', "DateTime.utc(1970, 1, 1, 0, 0, 0, 1, 500)"),
        ("timestamp", -1, 'new Date("1969-12-31T23:59:59.999Z")', "DateTime.utc(1969, 12, 31, 23, 59, 59, 999, 999)"),
        ("duration", 1, "1e-06", "Duration.zero"),
        ("duration", -1, "-1e-06", "Duration(seconds: -1, microseconds: 999999)"),
        ("duration", 1_234_567, "1.234567", "Duration(microseconds: 1234)"),
    ],
)
def test_javascript_and_dart_literals_equal_the_decoded_value(kind, payload, javascript, dart):
    assert wasm_temporal(kind, payload, lambda name: name) == javascript
    assert dart_temporal(kind, payload) == dart
