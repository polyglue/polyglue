from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
const Blob: bytes = [97, 0, 255];
const Empty: bytes = [];
const Nothing: optional<int32> = null;
const Some: optional<int32> = 5;
const Offset: optional<int16> = -3;
const Rate: optional<float64> = -0.0;
const Low: optional<int64> = -9223372036854775808;
const Label: optional<string> = "x";
const Packet: optional<bytes> = [1, 2];
interface Service { run(): void; }
"""


def project(root: Path, source: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "module.yaml").write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


NATIVE = r"""
enum Mode { Ready = 7, Worst = -2147483648 }
flags Access { Read = 1, Write = 2 }
const Low: int64 = -9223372036854775808;
const High: uint64 = 18446744073709551615;
const Count: int16 = -3;
const Least: int8 = -128;
const Wide: uint32 = 4294967295;
const Enabled: bool = false;
const Ratio: float32 = 0.1;
const Largest: float32 = -3.4028235e38;
const Tiny: float64 = 5e-324;
const Zero: float64 = -0.0;
const Name: string = "a\"???=\u00e9";
const Nul: string = "a\u00001";
const Initial: Mode = Mode.Ready;
const Granted: Access = Access.Write;
const Primes: array<int64> = [2, -9223372036854775808];
const Raw: array<uint8> = [1, 255];
const Labels: list<string> = ["x", "y\u0000z"];
const Modes: list<Mode> = [Mode.Worst];
const Grants: list<Access> = [Access.Read];
const Nothing: list<Mode> = [];
const Blob: bytes = [97, 0, 255];
const Absent: optional<string> = null;
const Some: optional<int32> = 5;
const Label: optional<string> = "x\u0000";
const Packet: optional<bytes> = [1, 2];
"""


# A number is a macro in C, so it works in a constant expression, and a value with memory is a constant object.
def test_c_constants_keep_their_exact_values(tmp_path):
    Compiler.from_file(project(tmp_path / "input", NATIVE)).generate("c", tmp_path / "out")
    text = (tmp_path / "out/c/demo/constants.h").read_text(encoding="utf-8")

    for line in (
        "#define DEMO_LOW INT64_MIN",
        "#define DEMO_HIGH UINT64_C(18446744073709551615)",
        "#define DEMO_COUNT (-3)",
        "#define DEMO_LEAST INT8_MIN",
        "#define DEMO_WIDE 4294967295u",
        "#define DEMO_ENABLED 0",
        "#define DEMO_RATIO 0.1f",
        "#define DEMO_LARGEST (-3.4028235e+38f)",
        "#define DEMO_TINY 5e-324",
        "#define DEMO_ZERO (-0.0)",
        "#define DEMO_INITIAL DEMO_MODE_READY",
        "#define DEMO_GRANTED DEMO_ACCESS_WRITE",
        r'static const polyglue_bytes_view DEMO_NAME = {(const uint8_t *)"a\"?\?\?=\303\251", 8};',
        r'static const polyglue_bytes_view DEMO_NUL = {(const uint8_t *)"a\0001", 3};',
        "static const int64_t DEMO_PRIMES_ITEMS[] = {INT64_C(2), INT64_MIN};",
        "static const polyglue_list DEMO_PRIMES = {DEMO_PRIMES_ITEMS, 2};",
        "static const uint8_t DEMO_RAW_ITEMS[] = {1, 255};",
        "static const polyglue_bytes_view DEMO_RAW = {DEMO_RAW_ITEMS, 2};",
        "static const demo_mode DEMO_MODES_ITEMS[] = {DEMO_MODE_WORST};",
        "static const polyglue_list DEMO_NOTHING = {NULL, 0};",
        "static const polyglue_bytes_view *const DEMO_ABSENT = NULL;",
        "static const int32_t DEMO_SOME_VALUE = 5;",
        "static const int32_t *const DEMO_SOME = &DEMO_SOME_VALUE;",
        r'static const polyglue_bytes_view DEMO_PACKET_VALUE = {(const uint8_t *)"\001\002", 2};',
    ):
        assert f"{line}\n" in text


# A C++ constant needs no code at the start of the app unless its type owns memory.
def test_cpp_constants_keep_their_exact_values(tmp_path):
    Compiler.from_file(project(tmp_path / "input", NATIVE)).generate("cpp", tmp_path / "out")
    text = (tmp_path / "out/cpp/demo/Constants.hpp").read_text(encoding="utf-8")

    for line in (
        "constexpr std::int64_t LOW = INT64_MIN;",
        "constexpr std::uint64_t HIGH = 18446744073709551615u;",
        "constexpr bool ENABLED = false;",
        "constexpr float RATIO = 0.1f;",
        "constexpr float LARGEST = -3.4028235e+38f;",
        "constexpr double ZERO = -0.0;",
        r'constexpr std::string_view NAME = "a\"?\?\?=\303\251";',
        r'constexpr std::string_view NUL{ "a\0001", 3 };',
        "constexpr Mode INITIAL = Mode::Ready;",
        "constexpr Access GRANTED = Access::Write;",
        "const std::vector<std::int64_t> PRIMES = {2, INT64_MIN};",
        r'const std::vector<std::string> LABELS = {"x", std::string("y\000z", 3)};',
        "const std::vector<Mode> NOTHING = {};",
        "const std::vector<std::uint8_t> BLOB = {0x61, 0x00, 0xff};",
        "const std::optional<std::string> ABSENT = std::nullopt;",
        "constexpr std::optional<std::int32_t> SOME = 5;",
        r'const std::optional<std::string> LABEL = std::string("x\000", 2);',
        "const std::optional<std::vector<std::uint8_t>> PACKET = std::vector<std::uint8_t>{0x01, 0x02};",
    ):
        assert f"inline {line}\n" in text

    assert "#include <string_view>\n" in text


# A field default is written like the constant of its type, and an optional list names its type.
def test_cpp_field_defaults_keep_their_exact_values(tmp_path):
    source = r"""
enum Mode { Ready = 7 }
flags Rights { High = 2147483648 }
private const Greeting: string = "\u0000hi";
record Settings {
    label: optional<string> = Greeting;
    enabled: bool = true;
    small: int8 = -128;
    ratio: float32 = -0.0;
    mode: optional<Mode> = Mode.Ready;
    rights: Rights = Rights.High;
    absent: optional<int32> = null;
    samples: array<float32> = [-0.0, 1.5];
    missing: optional<array<int32>> = null;
    exact: optional<array<uint64>> = [18446744073709551615];
    account: int32;
}
"""
    Compiler.from_file(project(tmp_path / "input", source)).generate("c", tmp_path / "out")
    text = (tmp_path / "out/cpp/demo/Settings.hpp").read_text(encoding="utf-8")

    for line in (
        r'std::optional<std::string> label = std::string("\000hi", 3);',
        "bool enabled = true;",
        "std::int8_t small = -128;",
        "float ratio = -0.0f;",
        "std::optional<Mode> mode = Mode::Ready;",
        "Rights rights = Rights::High;",
        "std::optional<std::int32_t> absent = std::nullopt;",
        "std::vector<float> samples = {-0.0f, 1.5f};",
        "std::optional<std::vector<std::int32_t>> missing = std::nullopt;",
        "std::optional<std::vector<std::uint64_t>> exact = std::vector<std::uint64_t>{18446744073709551615u};",
        "std::int32_t account{};",
    ):
        assert f"    {line}\n" in text

    # C has no defaults.
    assert "    int32_t account;\n} demo_settings;" in (tmp_path / "out/c/demo/settings.h").read_text(encoding="utf-8")


# Dart reads bytes constants as read-only Uint8List views and keeps an optional const when its payload is, while a 64-bit payload in the portable profile needs BigInt and stays final.
def test_optional_and_bytes_constants_become_dart_values(tmp_path):
    Compiler.from_file(project(tmp_path / "input", SOURCE)).generate("dart", tmp_path / "out")
    constants = (tmp_path / "out" / "dart" / "lib" / "src" / "constants.dart").read_text(encoding="utf-8")

    assert "import 'dart:typed_data';" in constants
    assert "final Uint8List blob = Uint8List.fromList([97, 0, 255]).asUnmodifiableView();" in constants
    assert "final Uint8List empty = Uint8List.fromList([]).asUnmodifiableView();" in constants
    assert "final Uint8List? packet = Uint8List.fromList([1, 2]).asUnmodifiableView();" in constants
    assert "const int? nothing = null;" in constants and "const int? some = 5;" in constants
    assert "final BigInt? low = BigInt.parse('-9223372036854775808');" in constants


def test_absent_optional_bytes_constant_stays_null_in_dart(tmp_path):
    Compiler.from_file(project(tmp_path / "input", "const Packet: optional<bytes> = null; interface Service { run(): void; }")).generate("dart", tmp_path / "out")
    constants = (tmp_path / "out" / "dart" / "lib" / "src" / "constants.dart").read_text(encoding="utf-8")

    assert "const Uint8List? packet = null;" in constants


# Kotlin and JS/TS hand out bytes constants that no caller can change, Objective-C builds immutable NSData and every target keeps an absent optional and the int64 minimum exact.
def test_optional_and_bytes_constants_become_managed_values(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input", SOURCE))
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("objc", tmp_path / "objc")
    compiler.generate("wasm", tmp_path / "wasm")
    kotlin = (tmp_path / "kotlin/kotlin/demo/Constants.kt").read_text(encoding="utf-8")
    objc = (tmp_path / "objc/objc/internal/demo-constants.mm").read_text(encoding="utf-8")
    script = (tmp_path / "wasm" / "js" / "demo.mjs").read_text(encoding="utf-8")
    declarations = (tmp_path / "wasm" / "js" / "demo.d.mts").read_text(encoding="utf-8")

    assert "val BLOB: ByteArray get() = byteArrayOf(97, 0, -1)" in kotlin
    assert "val PACKET: ByteArray? get() = byteArrayOf(1, 2)" in kotlin
    assert "val NOTHING: Int? = null" in kotlin and "val LOW: Long? = Long.MIN_VALUE" in kotlin
    assert 'NSData *const DemoBlob = [NSData dataWithBytes:"\\x61\\x00\\xff" length:3];' in objc
    assert "NSNumber *const DemoNothing = nil;" in objc and "NSNumber *const DemoLow = @(INT64_MIN);" in objc
    assert 'NSData *const DemoPacket = [NSData dataWithBytes:"\\x01\\x02" length:2];' in objc
    assert "export const BLOB = Object.freeze([97, 0, 255]);" in script
    assert "export const NOTHING = null;" in script and "export const LOW = -9223372036854775808n;" in script
    assert "export const PACKET: readonly number[] | null;" in declarations


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [("const Blob: bytes = [256]; interface Service { run(): void; }", "cpp", "outside \\[0, 255\\]"), ('const Blob: bytes = "ab"; interface Service { run(): void; }', "cpp", "Invalid literal for bytes"), ("record Value { data: bytes = [256]; } interface Service { run(): void; }", "cpp", "outside \\[0, 255\\]")],
)
def test_invalid_bytes_literals_and_managed_targets_are_rejected(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path / "case", source)).validate(target)


def test_null_defaults_of_types_without_literal_values_stay_absent(tmp_path):
    plan = Compiler.from_file(project(tmp_path / "defaults", "record Visit { when: optional<date> = null; packet: optional<bytes> = null; id: optional<uuid> = null; } interface Service { visit(value: Visit): void; }")).validate("cpp")
    record = next(record for record in plan.records if record.type.cpp_name == "Visit")

    assert [(field.default.optional, field.default.payload) for field in record.fields] == [(True, None)] * 3
