import json
from importlib.metadata import version
from pathlib import Path

import pytest

from polyglue.cli import main
from polyglue.compiler import Compiler

ROOT = Path(__file__).resolve().parents[1]
BUILD_FILES = {".cmake", ".gradle", ".kts", ".props", ".targets", ".csproj", ".xcconfig"}


def module(folder: Path, manifest: str) -> Path:
    folder.mkdir()
    (folder / "shapes.idl").write_text("record Point { x: int32; y: int32; }\n", encoding="utf-8")
    (folder / "module.yaml").write_text(manifest, encoding="utf-8")
    return folder / "module.yaml"


# Building belongs to the app. The one exception is the Dart package description, because Dart finds code only through a package.
@pytest.mark.parametrize("target", ["c", "cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "python", "csharp"])
def test_a_module_holds_only_the_code_of_its_languages(tmp_path, target):
    files = [Path(name) for name in Compiler.from_file(ROOT / "examples/greetings/module.yaml").generate(target, tmp_path / "out")]
    folders = {"swift": {"c", "swift"}, "wasm": {"js"}}
    bridges = {"java": {"jni"}, "kotlin": {"jni"}, "dart": {"wire"}, "csharp": {"wire"}, "wasm": {"wire"}}

    # Every target writes the C++ API and its bridge. C and Swift also use the C API, Java and Kotlin add the JNI code, and Dart, C# and WebAssembly share the wire code.
    assert {name.parts[0] for name in files} == {"bridge", "cpp"} | folders.get(target, {target})
    assert {name.parts[1] for name in files if name.parts[0] == "bridge"} == {"common"} | bridges.get(target, set())
    assert not [name for name in files if name.suffix in BUILD_FILES or name.name in {"CMakeLists.txt", "Package.swift"} or "support" in name.parts]
    assert [name.as_posix() for name in files if name.suffix in {".json", ".yaml"}] == (["dart/pubspec.yaml"] if target == "dart" else [])


def test_the_dart_entry_is_named_after_the_package_and_the_pubspec_follows_the_module_version(tmp_path, capsys):
    unversioned = tmp_path / "unversioned"
    Compiler.from_file(ROOT / "examples/greetings/module.yaml").generate("dart", unversioned)
    config = module(tmp_path / "module", "module:\n  name: shapes\n  version: 1.2.0\nsources: [shapes.idl]\ntargets:\n  dart:\n    package: app_shapes\n")
    assert main(["support", "--config", str(config), "--json"]) == 0
    assert main(["generate", "--config", str(config)]) == 0
    support = Path(json.loads(capsys.readouterr().out.splitlines()[0])["output"])
    package = tmp_path / "module/generated/dart"
    pubspec = (package / "pubspec.yaml").read_text(encoding="utf-8")
    unversioned_pubspec = (unversioned / "dart/pubspec.yaml").read_text(encoding="utf-8")

    assert (unversioned / "dart/lib/greetings.dart").is_file()
    assert not (unversioned / "dart/lib/polyglue.dart").exists()
    assert "\nversion:" not in unversioned_pubspec and "name: greetings" in unversioned_pubspec
    assert (package / "lib/app_shapes.dart").is_file()
    assert "\nversion: 1.2.0\n" in pubspec and "    path: ../support/dart\n" in pubspec
    assert f"\nversion: {version('polyglue')}\n" in (support / "dart/pubspec.yaml").read_text(encoding="utf-8")
