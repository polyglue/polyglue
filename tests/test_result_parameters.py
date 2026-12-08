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


@pytest.mark.parametrize("target", ["kotlin", "swift"])
def test_result_parameters_outside_c_and_cpp_are_rejected(tmp_path, target):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } interface Judge { score(points: Result<int32, Fault>): int32; }")

    with pytest.raises(SemanticError, match="Result parameters currently require the C, C\\+\\+, C# or Python target"):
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

    with pytest.raises(SemanticError, match="Result record fields currently require the C, C\\+\\+, C# or Python target"):
        Compiler.from_file(config).generate("swift", tmp_path / "out")


# An async operation captures a result argument like any other argument and completes with nested results.
def test_c_and_cpp_async_operations_take_and_complete_with_results(tmp_path):
    bundle = tmp_path / "cpp"
    Compiler.from_file(EXAMPLE).generate("cpp", bundle)
    cpp = (bundle / "outcomes.hpp").read_text(encoding="utf-8")

    assert "virtual ::polyglue::Future<::std::optional<::polyglue::Result<int32_t, ::outcomes::Fault>>> decide(::polyglue::Result<::outcomes::Note, ::outcomes::Fault> note, ::std::vector<::polyglue::Result<::outcomes::Note, ::outcomes::Fault>> appeals) = 0;" in cpp


# An optional or a list embeds its result, so the result layout comes before theirs, and C++ maps them to std::optional and std::vector of polyglue::Result.
def test_c_and_cpp_optionals_and_lists_hold_business_results(tmp_path):
    bundle = tmp_path / "cpp"
    Compiler.from_file(EXAMPLE).generate("cpp", bundle)
    header = (bundle / "outcomes.h").read_text(encoding="utf-8")
    cpp = (bundle / "outcomes.hpp").read_text(encoding="utf-8")

    assert header.index("} outcomes_result_5_int32_fault_owned;") < header.index("typedef struct outcomes_optional_result_5_int32_fault {")
    assert header.index("} outcomes_result_5_int32_fault_owned;") < header.index("typedef struct outcomes_list_result_5_int32_fault {")
    assert "    const outcomes_result_4_note_fault *items;" in header
    assert "virtual ::std::vector<::polyglue::Result<int32_t, ::outcomes::Fault>> tally(::std::vector<::polyglue::Result<::outcomes::Note, ::outcomes::Fault>> notes) = 0;" in cpp
    assert "virtual ::std::optional<::polyglue::Result<int32_t, ::outcomes::Fault>> pick(::std::optional<::polyglue::Result<::outcomes::Note, ::outcomes::Fault>> note) = 0;" in cpp


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Judge { pick(note: optional<Result<int32, Fault>>): int32; }", "kotlin", "Results inside optionals and lists currently require the C, C\\+\\+, C# or Python target"),
        ("interface Judge { async tally(): list<Result<int32, Fault>>; }", "swift", "Results inside optionals and lists currently require the C, C\\+\\+, C# or Python target"),
        ("record Box { items: list<Result<int32, Fault>>; } interface Judge { box(): Box; }", "dart", "Result record fields currently require the C, C\\+\\+, C# or Python target"),
    ],
)
def test_nested_results_outside_c_and_cpp_are_rejected(tmp_path, source, target, message):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } " + source)

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).generate(target, tmp_path / "out")
