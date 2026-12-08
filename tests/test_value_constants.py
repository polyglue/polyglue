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


def test_optional_and_bytes_constants_keep_exact_values_in_c_and_cpp(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input", SOURCE))
    compiler.generate("cpp", tmp_path / "out")
    header = (tmp_path / "out" / "demo.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out" / "demo.hpp").read_text(encoding="utf-8")

    assert 'static const polyglue_bytes_view DEMO_BLOB = { (const uint8_t *)"a\\000\\377", UINT64_C(3) };' in header
    assert "static const demo_optional_int32 DEMO_NOTHING = DEMO_NATIVE_ZERO;" in header
    assert "static const demo_optional_float64 DEMO_RATE = { 1, (-0x0.0p+0) };" in header
    assert "static const demo_optional_int64 DEMO_LOW = { 1, INT64_MIN };" in header
    assert 'static const demo_optional_bytes DEMO_PACKET = { 1, { (const uint8_t *)"\\001\\002", UINT64_C(2) } };' in header
    assert header.index("typedef struct demo_optional_int32 {") < header.index("DEMO_NOTHING =")
    assert "inline const ::std::vector<::std::uint8_t> BLOB = ::std::vector<::std::uint8_t>{UINT8_C(97), UINT8_C(0), UINT8_C(255)};" in cpp
    assert "inline const ::std::vector<::std::uint8_t> EMPTY = ::std::vector<::std::uint8_t>{};" in cpp
    assert "inline constexpr ::std::optional<int32_t> NOTHING{};" in cpp and "inline constexpr ::std::optional<int32_t> SOME{ INT32_C(5) };" in cpp
    assert "inline constexpr ::std::optional<int16_t> OFFSET{ static_cast<int16_t>(INT16_C(-3)) };" in cpp
    assert 'inline const ::std::optional<::std::string> LABEL{ ::std::string("x", 1) };' in cpp and "#include <optional>" in cpp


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

    assert "final Uint8List? packet = null;" in constants


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("const Blob: bytes = [256]; interface Service { run(): void; }", "cpp", "outside \\[0, 255\\]"),
        ('const Blob: bytes = "ab"; interface Service { run(): void; }', "cpp", "Invalid literal for bytes"),
        ("const Some: optional<int32> = 5; interface Service { run(): void; }", "kotlin", "Optional and bytes constants currently require the C, C\\+\\+, C#, Dart, Java or Python target"),
        ("const Blob: bytes = [1]; interface Service { run(): void; }", "swift", "Optional and bytes constants currently require the C, C\\+\\+, C#, Dart, Java or Python target|Public constants currently require"),
        ("record Value { data: bytes = [1]; } interface Service { run(): void; }", "cpp", "Expected a scalar record default or explicit null"),
    ],
)
def test_invalid_bytes_literals_and_managed_targets_are_rejected(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path / "case", source)).validate(target)


def test_null_defaults_of_types_without_literal_values_stay_absent(tmp_path):
    plan = Compiler.from_file(project(tmp_path / "defaults", "record Visit { when: optional<date> = null; packet: optional<bytes> = null; } interface Service { visit(value: Visit): void; }")).validate("cpp")
    record = next(record for record in plan.records if record.type.cpp_name == "Visit")

    assert [(field.default.optional, field.default.payload) for field in record.fields] == [(True, None), (True, None)]
