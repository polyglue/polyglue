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
    header = (bundle / "outcomes.h").read_text(encoding="utf-8")
    cpp = (bundle / "outcomes.hpp").read_text(encoding="utf-8")

    assert "outcomes_result_5_int32_fault arg1, outcomes_result_4_note_fault arg2, outcomes_result_4_void_fault arg3, int32_t *result" in header
    assert "polyglue_private_check_outcomes_result_4_note_fault(arg2, &inputSize)" in header
    assert "virtual int32_t score(::polyglue::Result<int32_t, ::outcomes::Fault> points, ::polyglue::Result<::outcomes::Note, ::outcomes::Fault> note, ::polyglue::Result<void, ::outcomes::Fault> done) = 0;" in cpp


@pytest.mark.parametrize(("source", "target"), [("enum Fault { Bad = 1, } interface Judge { score(points: Result<int32, Fault>): int32; }", "kotlin"), ("enum Fault { Bad = 1, } interface Judge { async score(points: Result<int32, Fault>): int32; }", "cpp")])
def test_result_parameters_outside_synchronous_c_and_cpp_operations_are_rejected(tmp_path, source, target):
    config = write_module(tmp_path, source)

    with pytest.raises(SemanticError, match="Result parameters currently require a synchronous operation on the C or C\\+\\+ target"):
        Compiler.from_file(config).generate(target, tmp_path / "out")


# A record embeds its result fields, so each result layout comes before the record, and the ABI inventory sizes it in place.
def test_c_and_cpp_records_hold_business_results_as_fields(tmp_path):
    bundle = tmp_path / "cpp"
    Compiler.from_file(EXAMPLE).generate("cpp", bundle)
    header = (bundle / "outcomes.h").read_text(encoding="utf-8")
    cpp = (bundle / "outcomes.hpp").read_text(encoding="utf-8")

    assert header.index("} outcomes_result_4_note_fault_owned;") < header.index("typedef struct outcomes_verdict {")
    assert header.count("typedef struct outcomes_result_4_note_fault {") == 1
    assert "    outcomes_result_4_note_fault_owned note;\n} outcomes_verdict_owned;" in header
    assert "    ::polyglue::Result<::outcomes::Note, ::outcomes::Fault> note;" in cpp
    assert cpp.index("struct Conversion<outcomes_result_4_note_fault> {") < cpp.index("struct Conversion<outcomes_verdict> {")
    assert '"name": "outcomes_result_4_note_fault"' in (bundle / "polyglue-abi.json").read_text(encoding="utf-8")


def test_result_record_fields_outside_c_and_cpp_are_rejected(tmp_path):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } record Verdict { points: Result<int32, Fault>; } interface Judge { score(verdict: Verdict): int32; }")

    with pytest.raises(SemanticError, match="Result record fields currently require the C or C\\+\\+ target"):
        Compiler.from_file(config).generate("swift", tmp_path / "out")
