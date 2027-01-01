from pathlib import Path

import pytest

from polyglue.compiler import Compiler


def write_module(tmp_path: Path, source: str) -> Path:
    (tmp_path / "outcomes.idl").write_text(source, encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module:\n  name: outcomes\nsources: [outcomes.idl]\n", encoding="utf-8")
    return config


# A result that only an optional or a list holds needs the same conversions as one an operation names, so every target finds it in the plan once.
@pytest.mark.parametrize("target", ("c", "cpp", "swift", "objc", "kotlin", "java", "dart", "wasm", "python", "csharp"))
def test_a_result_only_an_optional_or_a_list_holds_joins_the_plan(tmp_path, target):
    config = write_module(tmp_path, "enum Fault { Bad = 1, } record Verdict { pending: optional<Result<void, Fault>>; note: Result<string, Fault>; } interface Judge +cpp { repeat(step: Result<bool, Fault>): list<Result<int64, Fault>>; note(): Result<string, Fault>; }")
    results = [result.c_name for result in Compiler.from_file(config).validate(target).results]

    assert sorted(results) == ["outcomes_result_4_bool_fault", "outcomes_result_4_void_fault", "outcomes_result_5_int64_fault", "outcomes_result_6_string_fault"]
