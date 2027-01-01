import json
from pathlib import Path

import pytest
from swift_output import swift_files

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
@swift.nothrow
interface TextFormat +cpp {
    static upper(text: string): string;
    static async load(name: string): string;
}

interface Price +cpp {
    @swift.nothrow
    static create(cents: int64): Price;

    @swift.nothrow
    label(): string;

    split(parts: int32): int64;
}

interface Clock +cpp +swift {
    @swift.nothrow
    static zone(): string;

    now(): int64;
}
"""


def compiler(tmp_path, source: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: labels}\nsources: [labels.idl]\ntargets: {swift: {}, objc: {}, cpp: {}}\n", encoding="utf-8")
    (tmp_path / "labels.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


# The C++ and C files of a bundle as text and the digest of its ABI.
def contract(bundle: Path, target: str) -> tuple[list[str], str]:
    files = sorted(path for folder in ("bridge", "c", "cpp") for path in (bundle / folder).rglob("*.*"))
    manifest = json.loads((bundle / "polyglue-manifest.json").read_text(encoding="utf-8"))

    assert files

    return [path.read_text(encoding="utf-8") for path in files], manifest["bundles"]["labels"][target]["abi"]


def test_only_annotated_synchronous_operations_lose_throws_and_stop_with_their_name(tmp_path):
    compiler(tmp_path, SOURCE)
    files = swift_files(tmp_path / "module.yaml", tmp_path / "swift")

    assert "public static func upper(text: String) -> String {\n        TextFormatProxy.upper(text: text)\n    }" in files["TextFormat.swift"]
    assert "public static func load(name: String) async throws -> String {" in files["TextFormat.swift"]
    assert "public static func create(cents: Int64) -> Price {" in files["Price.swift"] and "public func label() -> String {" in files["Price.swift"]
    assert "public func split(parts: Int32) throws -> Int64 {" in files["Price.swift"]
    assert "public static func zone() -> String {" in files["Clock.swift"] and "func now() throws -> Int64" in files["Clock.swift"]
    assert 'Bridge.unfailing("labels.TextFormat.upper") { try Bridge.call(Bridge.Text.self) { memory, result, owner, details in' in files["TextFormat.swift"]


def test_the_annotation_changes_no_contract_and_no_other_language(tmp_path):
    plain = tmp_path / "plain"
    plain.mkdir()
    annotated = compiler(tmp_path, SOURCE)
    unannotated = compiler(plain, SOURCE.replace("@swift.nothrow\n", "\n"))

    for target in ("cpp", "c", "swift", "objc"):
        annotated.generate(target, tmp_path / f"out-{target}")
        unannotated.generate(target, plain / f"out-{target}")
        assert contract(tmp_path / f"out-{target}", target) == contract(plain / f"out-{target}", target)


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("@swift.nothrow interface Clock { now(): int64; }", "Clock, which Swift can implement"),
        ("@swift.nothrow interface Clock +cpp +swift { static zone(): string; now(): int64; }", "Clock, which Swift can implement"),
        ("interface Base { now(): int64; } @swift.nothrow interface Clock : Base +cpp +swift { static zone(): string; }", "Clock, which Swift can implement"),
        ("@swift.nothrow interface Clock +cpp { async later(): int64; }", "Clock, which has no synchronous operation of its own"),
        ("interface Clock +cpp { @swift.nothrow async later(): int64; }", "Clock.later, because an async operation throws when it is cancelled"),
        ("interface Clock { @swift.nothrow now(): int64; }", "Clock.now, which Swift can implement"),
        ("@swift.nothrow record Clock { hour: int32; }", "a record"),
    ],
)
def test_the_annotation_is_rejected_on_every_target_where_swift_must_be_able_to_throw(tmp_path, source, message):
    with pytest.raises(SemanticError, match=f"@swift.nothrow is not allowed on {message}") as raised:
        compiler(tmp_path, source).validate("cpp")

    assert raised.value.code == "ANNOTATION_PLACEMENT"
