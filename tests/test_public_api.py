import json
from pathlib import Path

import pytest

from polyglue.compiler import Compiler

SOURCE = """
record Page<T> { items: list<T>; next: optional<string>; }
record User { userName: string; }
specialize Page<User> as UserPage;
interface Feed { load(pageSize: int32): Page<User>; peer(): Feed; }
"""
TARGETS = ("c", "cpp", "swift", "objc", "kotlin", "java", "dart", "python", "csharp", "wasm", "typescript", "flutter")
NAMED = {"swift", "objc", "kotlin", "python", "csharp"}


def digests(root: Path, source: str = SOURCE, settings: str = "") -> dict[str, tuple[str, str]]:
    root.mkdir(parents=True)
    (root / "main.idl").write_text(source, encoding="utf-8")
    declared = "\n".join(f"  {target}: {{}}" for target in TARGETS if f"\n  {target}:" not in settings)
    (root / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [main.idl]\ntargets:\n{declared}{settings}\n", encoding="utf-8")
    compiler = Compiler.from_file(root / "module.yaml")
    recorded = {}

    for target in TARGETS:
        output = compiler.prepare_output(target)
        compiler.generate(target, output)
        manifest = json.loads((output / "polyglue-manifest.json").read_text(encoding="utf-8"))
        recorded[target] = (manifest["abi"], manifest["public_api"])

    return recorded


@pytest.fixture(scope="module")
def original(tmp_path_factory) -> dict[str, tuple[str, str]]:
    return digests(tmp_path_factory.mktemp("original") / "module")


def changed(before: dict[str, tuple[str, str]], after: dict[str, tuple[str, str]], index: int) -> set[str]:
    return {target for target in TARGETS if before[target][index] != after[target][index]}


def test_every_target_records_one_abi_and_its_own_public_digest(original):
    assert len({abi for abi, _ in original.values()}) == 1
    assert len({public for _, public in original.values()}) == len(TARGETS)
    assert all(len(value) == 64 for pair in original.values() for value in pair)


def test_a_renamed_public_declaration_changes_only_the_public_digest_of_its_language(tmp_path, original):
    renamed = digests(tmp_path / "module", SOURCE.replace("record User", '@kotlin.name("Person")\n@swift.name("Member")\nrecord User'))

    assert changed(original, renamed, 0) == set()
    assert changed(original, renamed, 1) == {"kotlin", "swift"}


def test_a_renamed_parameter_changes_the_digest_of_the_languages_that_name_arguments(tmp_path, original):
    renamed = digests(tmp_path / "module", SOURCE.replace("pageSize", "amount"))

    assert changed(original, renamed, 0) == set()
    assert changed(original, renamed, 1) == NAMED


# A Flutter plugin exports the Dart package of its module, so a renamed Dart package changes both.
def test_a_package_setting_changes_the_digest_of_its_target(tmp_path, original):
    settings = "\n  kotlin: {package: com.app.demo}\n  csharp: {assembly: Demo.Checks}\n  objc: {prefix: DMO}\n  typescript: {module: '@app/demo'}\n  dart: {package: app_demo}"
    moved = digests(tmp_path / "module", settings=settings)

    assert changed(original, moved, 0) == set()
    assert changed(original, moved, 1) == {"kotlin", "csharp", "objc", "typescript", "dart", "flutter"}


def test_a_changed_contract_changes_both_digests_of_every_target(tmp_path, original):
    grown = digests(tmp_path / "module", SOURCE.replace("userName: string;", "userName: string; age: int32;"))

    assert changed(original, grown, 0) == set(TARGETS) and changed(original, grown, 1) == set(TARGETS)
