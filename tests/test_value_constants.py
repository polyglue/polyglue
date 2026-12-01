from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
const Blob: bytes = [97, 0, 255];
const Empty: bytes = [];
const Nothing: optional<int32> = null;
const Some: optional<int32> = 5;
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
    header = (tmp_path / "out" / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out" / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert 'static const polyglue_bytes_view POLYGLUE_DEMO_BLOB = { (const uint8_t *)"a\\000\\377", UINT64_C(3) };' in header
    assert "static const polyglue_demo_optional_int32 POLYGLUE_DEMO_NOTHING = POLYGLUE_DEMO_NATIVE_ZERO;" in header
    assert "static const polyglue_demo_optional_float64 POLYGLUE_DEMO_RATE = { 1, (-0x0.0p+0) };" in header
    assert "static const polyglue_demo_optional_int64 POLYGLUE_DEMO_LOW = { 1, INT64_MIN };" in header
    assert 'static const polyglue_demo_optional_bytes POLYGLUE_DEMO_PACKET = { 1, { (const uint8_t *)"\\001\\002", UINT64_C(2) } };' in header
    assert header.index("typedef struct polyglue_demo_optional_int32 {") < header.index("POLYGLUE_DEMO_NOTHING =")
    assert "inline const ::std::vector<::std::uint8_t> BLOB = ::std::vector<::std::uint8_t>{UINT8_C(97), UINT8_C(0), UINT8_C(255)};" in cpp
    assert "inline const ::std::vector<::std::uint8_t> EMPTY = ::std::vector<::std::uint8_t>{};" in cpp
    assert "inline constexpr ::std::optional<int32_t> NOTHING{};" in cpp and "inline constexpr ::std::optional<int32_t> SOME{ INT32_C(5) };" in cpp
    assert 'inline const ::std::optional<::std::string> LABEL{ ::std::string("x", 1) };' in cpp and "#include <optional>" in cpp


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("const Blob: bytes = [256]; interface Service { run(): void; }", "cpp", "outside \\[0, 255\\]"),
        ('const Blob: bytes = "ab"; interface Service { run(): void; }', "cpp", "Invalid literal for bytes"),
        ("const Some: optional<int32> = 5; interface Service { run(): void; }", "kotlin", "Optional and bytes constants currently require the C or C\\+\\+ target"),
        ("const Blob: bytes = [1]; interface Service { run(): void; }", "swift", "Optional and bytes constants currently require the C or C\\+\\+ target|Public constants currently require"),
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
