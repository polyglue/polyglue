from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

RESERVATION = """
private const Opening: date = "2028-02-29";
record Reservation {
    guest: string;
    day: date = Opening;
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
    "cpp": ["::std::chrono::sys_days{::std::chrono::days{21243}}", "::std::chrono::microseconds{INT64_C(-1)}", "::std::chrono::nanoseconds{INT64_C(5400000000000)}", "::std::vector<::std::uint8_t>{0x00, 0x7f, 0xff}", "::std::chrono::nanoseconds{INT64_MIN}", "initialStamp = ::std::vector<::std::uint8_t>{}"],
    "swift": ["PolyGlueDate(uncheckedEpochDays: 21243)", "PolyGlueTimestamp(microseconds: -1)", "PolyGlueDuration(nanoseconds: 5400000000000)", "Foundation.Data([0x00, 0x7f, 0xff])", "PolyGlueDuration(nanoseconds: -9223372036854775808)", "stamp: Foundation.Data? = Foundation.Data([])"],
    "objc": [
        "[PolyGlueDate dateWithDaysSinceEpoch:INT64_C(21243)]",
        "[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:INT64_C(-1)]",
        "[PolyGlueDuration durationWithNanoseconds:INT64_C(5400000000000)]",
        '[NSData dataWithBytes:"\\x00\\x7f\\xff" length:3]',
        "[PolyGlueDuration durationWithNanoseconds:INT64_MIN]",
        '[NSData dataWithBytes:"" length:0]',
    ],
    "kotlin": ["decodeDate(21243L)", "decodeTimestamp(-1L)", "decodeDuration(5400000000000L)", "kotlin.byteArrayOf(0, 127, -1)", "decodeDuration(kotlin.Long.MIN_VALUE)", "kotlin.byteArrayOf()"],
    "java": ["TimeValues.decodeDate(21243L)", "TimeValues.decodeTimestamp(-1L)", "TimeValues.decodeDuration(5400000000000L)", "new byte[] {(byte) 0, (byte) 127, (byte) 255}", "TimeValues.decodeDuration(java.lang.Long.MIN_VALUE)", "new byte[] {}"],
    "dart": [
        "PolyGlueDate.fromDaysSinceEpoch(21243)",
        "PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('-1'))",
        "PolyGlueDuration.fromNanoseconds(BigInt.parse('5400000000000'))",
        "Uint8List.fromList([0, 127, 255])",
        "BigInt.parse('-9223372036854775808')",
        "import 'package:polyglue_support/byte_equality.dart';",
    ],
    "wasm": ["PolyGlueDate.fromEpochDays(21243)", "options.at : -1n;", "options.stay : 5400000000000n;", "globalThis.Uint8Array.of(0, 127, 255)", "options.longest : -9223372036854775808n;", "globalThis.Uint8Array.of()"],
    "python": ["polyglue_datetime.date(2028, 2, 29)", "polyglue_timestamp.PolyGlueTimestamp(-1)", "polyglue_duration.PolyGlueDuration(5400000000000)", 'photo: bytes = b"\\x00\\x7f\\xff"', "polyglue_duration.PolyGlueDuration(-9223372036854775808)", 'stamp: bytes | None = b""'],
    "csharp": ["new global::System.DateOnly(2028, 2, 29)", "new global::PolyGlue.PolyGlueTimestamp(-1L)", "new global::PolyGlue.PolyGlueDuration(5400000000000L)", "[0, 127, 255]", "new global::PolyGlue.PolyGlueDuration(long.MinValue)", "[])"],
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


# A field named after the Kotlin root package hides it, so the defaults beside it leave the prefix out, while the package of the support library keeps its name.
def test_a_kotlin_field_that_hides_the_root_package_keeps_the_support_package(tmp_path):
    project(tmp_path / "input", 'record Slot { kotlin: duration = "-PT9223372036.854775808S"; photo: bytes = [1]; } interface Desk { take(value: Slot): void; }').generate("kotlin", tmp_path / "out")
    output = "\n".join(path.read_text(encoding="utf-8") for path in (tmp_path / "out").rglob("Slot.kt"))

    assert "= polyglue.support.kotlin.decodeDuration(Long.MIN_VALUE)" in output and "= byteArrayOf(1)" in output
