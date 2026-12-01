from pathlib import Path

import pytest
from generated_files import body

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def project(path: Path, source: str) -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    return config


def test_dart_enum_and_flags_lists_convert_every_element_through_the_declared_type(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/lists/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    record = (src / "polyglue_catalog_value_selection.dart").read_text(encoding="utf-8")
    adapter = (src / "polyglue_catalog_interface_catalog_adapter.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")
    modes = "_polyglueArray.nominalList<Mode>(true, Mode.fromRawValue, (value) => value.rawValue)"
    grants = "_polyglueArray.nominalList<Access>(false, Access.fromBits, (value) => value.bits)"

    assert "import 'polyglue_catalog_enum_mode.dart';" in record
    assert "import 'polyglue_catalog_flags_access.dart';" in record
    assert f"modes = {modes}.snapshot(modes)" in record
    assert f"values.readArray(offset + 1 + 1, {grants})" in record
    assert f"inputValues.writeArray(0, {modes}, _arg1, PolyGlueStatus.invalidArgument);" in adapter
    assert f"outputValues.readArray(0, {grants})" in adapter
    assert "references->array<polyglue_catalog_enum_mode>(offset + 0, POLYGLUE_LIST_I32, view)" in bridge
    assert "inputValues->array<polyglue_catalog_flags_access>(0, POLYGLUE_LIST_U32, view)" in bridge


def test_dart_constants_are_compile_time_values_or_frozen_finals(tmp_path):
    Compiler.from_file(EXAMPLES / "native-constants/module.yaml").generate("dart", tmp_path / "dart")
    constants = (tmp_path / "dart/dart/lib/src/constants.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/polyglue_generated_limits.dart").read_text(encoding="utf-8")

    assert "export 'src/constants.dart';" in barrel
    assert body(constants).startswith("import 'dart:typed_data';\n\nimport 'polyglue_limits_enum_level.dart';\nimport 'polyglue_limits_flags_access.dart';\n\n")
    assert "const int maxItems = 128;\n" in constants
    assert "final BigInt smallest = BigInt.parse('-9223372036854775808');\n" in constants
    assert "final BigInt largest = BigInt.parse('18446744073709551615');\n" in constants
    assert "const double negativeZero = -0.0;\n" in constants
    assert "const double ratio = 0.1;\n" in constants
    assert 'const String name = "Ol\\u00e1 \\"PolyGlue\\" ??=";\n' in constants
    assert "const Level defaultLevel = Level.High;\n" in constants
    assert "const Access writeAccess = Access.Write;\n" in constants
    assert "const List<Level> levels = [Level.Low, Level.High];\n" in constants
    assert "const List<int> nothing = [];\n" in constants
    assert "final Float64List weights = Float64List.fromList([0.5, -0.0, 1e+308]).asUnmodifiableView();\n" in constants


def test_dart_constants_freeze_wide_and_boolean_sequences_and_import_only_what_they_use(tmp_path):
    source = "const Wide: list<int64> = [-9223372036854775808, 1]; const Huge: array<uint64> = [18446744073709551615]; const Bits: array<bool> = [true, false]; const Count: int32 = 2; interface Service { run(): void; }"
    Compiler.from_file(project(tmp_path / "wide", source)).generate("dart", tmp_path / "wide-dart")
    constants = (tmp_path / "wide-dart/dart/lib/src/constants.dart").read_text(encoding="utf-8")

    expected = "final List<bool> bits = List<bool>.unmodifiable([true, false]);\nconst int count = 2;\nfinal List<BigInt> huge = List<BigInt>.unmodifiable([BigInt.parse('18446744073709551615')]);\nfinal List<BigInt> wide = List<BigInt>.unmodifiable([BigInt.parse('-9223372036854775808'), BigInt.parse('1')]);\n"

    assert body(constants) == expected


def test_dart_rejects_a_constant_named_like_a_keyword(tmp_path):
    source = "const Late: int32 = 1; interface Service { run(): void; }"

    with pytest.raises(SemanticError, match="Dart reserves the constant name: late"):
        Compiler.from_file(project(tmp_path / "keyword", source)).generate("dart", tmp_path / "keyword-dart")
