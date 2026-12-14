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


def test_result_parameters_outside_c_and_cpp_are_rejected(tmp_path):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } interface Judge { score(points: Result<int32, Fault>): int32; }")

    with pytest.raises(SemanticError, match="Result parameters currently require the C, C\\+\\+, C#, Dart, Java, JS/TS, Kotlin, Python or Swift target"):
        Compiler.from_file(config).generate("objc", tmp_path / "out")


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

    with pytest.raises(SemanticError, match="Result record fields currently require the C, C\\+\\+, C#, Dart, Java, JS/TS, Kotlin, Python or Swift target"):
        Compiler.from_file(config).generate("objc", tmp_path / "out")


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


# Dart reads and writes a result at its own offset inside a record, an optional and a list, imports the result classes where a value holds one and emits each result codec once in the glue.
def test_dart_passes_results_inside_records_optionals_and_lists(tmp_path):
    example = Path(__file__).resolve().parents[1] / "examples/dart/referee/module.yaml"
    Compiler.from_file(example).generate("dart", tmp_path / "out")
    source = tmp_path / "out" / "dart" / "lib" / "src"
    record = (source / "referee_verdict.dart").read_text(encoding="utf-8")
    adapter = (source / "referee_referee_adapter.dart").read_text(encoding="utf-8")
    scorer = (source / "referee_scorer_adapter.dart").read_text(encoding="utf-8")
    glue = (tmp_path / "out" / "referee-dart.cpp").read_text(encoding="utf-8")

    assert "import 'package:polyglue_support/result.dart';" in record
    assert "if (value.points.isSuccess) { words[offset + 0] = 0; words[offset + 0 + 1] = checkedInt(value.points.value, 32, true); } else { words[offset + 0] = 1;" in record
    assert "1 => switch (output[0 + 1]) { 0 => Result<int, Denial>.success(decodeInt(output[0 + 1 + 1], 32, true))," in adapter
    assert "switch (input[1]) { 0 => VoidResult<Failure>.success(), 1 => VoidResult<Failure>.failure(readFailure(input, 2, inputValues))," in scorer
    assert "if (_arg2.isSuccess) { input[1] = 0; } else { input[1] = 1; writeFailure(_arg2.error, input, 2, inputValues, PolyGlueStatus.invalidArgument); }" in adapter
    assert glue.count("static ::polyglue::Status readRefereeResult5Int32Denial(") == 1


# A JVM result reads and writes its tag word at the offset of the value that holds it, and a list element's result has its own in-memory codec.
def test_kotlin_and_java_pass_results_inside_records_and_lists(tmp_path):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } record Verdict { points: Result<int32, Fault>; history: list<Result<string, Fault>>; } interface Judge +cpp { review(verdict: Verdict): Verdict; }")
    compiler = Compiler.from_file(config)
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("java", tmp_path / "java")
    results = (tmp_path / "kotlin/kotlin/outcomes/_polyglue-results.kt").read_text(encoding="utf-8")
    glue = (tmp_path / "kotlin/outcomes-kotlin.cpp").read_text(encoding="utf-8")
    codecs = (tmp_path / "java/java/outcomes/PolyGlueCodecs.java").read_text(encoding="utf-8")

    assert "internal fun polyglueRead_outcomes_result_5_int32_fault(words: kotlin.LongArray, offset: kotlin.Int): polyglue.support.PolyGlueResult<kotlin.Int, Fault> {" in results
    assert glue.index("class WordBridge {") < glue.index("static ::polyglue::Status readOutcomesResult6StringFault([[maybe_unused]] const std::uint64_t* words")
    assert "PolyGlueCodecs.writeOutcomesResult5Int32Fault(value.points(), words, offset + 0);" in codecs
    assert "static polyglue.support.PolyGlueResult<java.lang.Integer, Fault> readOutcomesResult5Int32Fault(long[] words, int offset) {" in codecs


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Judge { pick(note: optional<Result<int32, Fault>>): int32; }", "objc", "Results inside optionals and lists currently require the C, C\\+\\+, C#, Dart, Java, JS/TS, Kotlin, Python or Swift target"),
        ("interface Judge { async tally(): list<Result<int32, Fault>>; }", "objc", "Results inside optionals and lists currently require the C, C\\+\\+, C#, Dart, Java, JS/TS, Kotlin, Python or Swift target"),
        ("record Box { items: list<Result<int32, Fault>>; } interface Judge { box(): Box; }", "objc", "Result record fields currently require the C, C\\+\\+, C#, Dart, Java, JS/TS, Kotlin, Python or Swift target"),
    ],
)
def test_nested_results_on_targets_without_result_values_are_rejected(tmp_path, source, target, message):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } " + source)

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).generate(target, tmp_path / "out")
