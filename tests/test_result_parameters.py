from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/native-result-parameters/module.yaml"


def write_module(tmp_path: Path, source: str) -> Path:
    (tmp_path / "outcomes.idl").write_text(source, encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module:\n  name: outcomes\nsources: [outcomes.idl]\n", encoding="utf-8")
    return config


def test_c_and_cpp_pass_business_results_as_arguments(tmp_path):
    bundle = tmp_path / "cpp"
    Compiler.from_file(EXAMPLE).generate("cpp", bundle)
    header = (bundle / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (bundle / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert "polyglue_outcomes_result_5_int32_enum_fault arg1, polyglue_outcomes_result_10_value_note_enum_fault arg2, polyglue_outcomes_result_4_void_enum_fault arg3, int32_t *result" in header
    assert "polyglue_private_check_polyglue_outcomes_result_10_value_note_enum_fault(arg2, &inputSize)" in header
    assert "virtual int32_t score(::polyglue::Result<int32_t, ::outcomes::Fault> points, ::polyglue::Result<::outcomes::Note, ::outcomes::Fault> note, ::polyglue::Result<void, ::outcomes::Fault> done) = 0;" in cpp


@pytest.mark.parametrize(("source", "target"), [("enum Fault { Bad = 1, } interface Judge { score(points: Result<int32, Fault>): int32; }", "kotlin"), ("enum Fault { Bad = 1, } interface Judge { async score(points: Result<int32, Fault>): int32; }", "cpp")])
def test_result_parameters_outside_synchronous_c_and_cpp_operations_are_rejected(tmp_path, source, target):
    config = write_module(tmp_path, source)

    with pytest.raises(SemanticError, match="Result parameters currently require a synchronous operation on the C or C\\+\\+ target"):
        Compiler.from_file(config).generate(target, tmp_path / "out")
