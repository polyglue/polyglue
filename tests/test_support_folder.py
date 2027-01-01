import json
from pathlib import Path

import pytest

from polyglue import support_folder
from polyglue.cli import main
from polyglue.output_lock import output_lock


def project(root: Path, settings: str = "{name: shop, support: modules/support}", targets: str = "{cpp: {}, kotlin: {}}") -> Path:
    module = root / "modules/cart"
    module.mkdir(parents=True)
    (module / "cart.idl").write_text("record Cart { id: uint64; }", encoding="utf-8")
    (module / "module.yaml").write_text(f"module: {{name: cart}}\nsources: [cart.idl]\ntargets: {targets}\n", encoding="utf-8")
    (root / "polyglue.yaml").write_text(f"project: {settings}\nmodules: [modules/cart/module.yaml]\n", encoding="utf-8")
    return root / "polyglue.yaml"


def contents(folder: Path) -> dict[str, bytes]:
    return {path.relative_to(folder).as_posix(): path.read_bytes() for path in folder.rglob("*") if path.is_file()}


def test_the_support_folder_holds_each_component_of_the_declared_targets_once(tmp_path, capsys):
    config = project(tmp_path, targets="{cpp: {}, kotlin: {}, python: {}, dart: {web: true}, wasm: {}}")
    assert main(["support", "--config", str(config), "--json"]) == 0

    result = json.loads(capsys.readouterr().out)
    folder = tmp_path / "modules/support"
    manifest = json.loads((folder / "polyglue-manifest.json").read_text(encoding="utf-8"))
    names = set(contents(folder)) - {"polyglue-manifest.json"}

    assert result["output"] == str(folder) and set(result["files"]) == names == set(manifest["files"])
    assert (manifest["binary"], manifest["generator_version"], manifest["targets"]) == ("shop", result["version"], ["cpp", "dart", "kotlin", "python", "wasm"])
    assert {"c/include/polyglue/abi.h", "cmake/polyglue.cmake", "cmake/jni.cmake", "jni/load.cpp", "dart/src/call-abi.cpp", "dart/pubspec.yaml", "dart/lib/src/result.dart", "python/polyglue_support/object.py", "wasm/polyglue.mjs"} <= names
    assert not {name.split("/")[0] for name in names} & {"support", "swift", "objc", "csharp", "java"}
    assert not [name for name in names if "loadLibrary" in (folder / name).read_text(encoding="utf-8") and name.endswith((".java", ".kt"))]
    assert "const polyglueBinary = 'shop';" in (folder / "dart/lib/src/polyglue_binary.dart").read_text(encoding="utf-8")


def test_running_the_command_again_replaces_the_whole_folder(tmp_path):
    config = project(tmp_path)
    folder = tmp_path / "modules/support"
    assert main(["support", "--config", str(config)]) == 0
    first = contents(folder)

    # Another version left a file that is gone now, somebody edited one, and an interrupted run left its backup.
    (folder / "core/old.cpp").write_text("old", encoding="utf-8")
    (folder / "c/include/polyglue/abi.h").write_text("edited", encoding="utf-8")
    manifest = json.loads(first["polyglue-manifest.json"]) | {"generator_version": "0.0.1", "format": 7}
    (folder / "polyglue-manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
    backup = folder.with_name(".support.polyglue-previous")
    backup.mkdir()
    (backup / "polyglue-manifest.json").write_text(json.dumps(manifest), encoding="utf-8")

    assert main(["support", "--config", str(config)]) == 0
    assert contents(folder) == first
    assert not backup.exists()


@pytest.mark.parametrize("manifest", [None, "{", "[]", '{"target": "cpp"}'])
def test_a_folder_polyglue_did_not_write_stays_as_it_is(tmp_path, capsys, manifest):
    config = project(tmp_path)
    folder = tmp_path / "modules/support"
    folder.mkdir()
    (folder / "notes.txt").write_text("mine", encoding="utf-8")

    if manifest is not None:
        (folder / "polyglue-manifest.json").write_text(manifest, encoding="utf-8")

    before = contents(folder)
    assert main(["support", "--config", str(config)]) == 1
    assert "OUTPUT_UNOWNED" in capsys.readouterr().err
    assert contents(folder) == before


@pytest.mark.parametrize("recovered", [False, True])
def test_a_failed_exchange_puts_the_old_folder_back(tmp_path, monkeypatch, capsys, recovered):
    config = project(tmp_path)
    folder = tmp_path / "modules/support"
    rename = Path.rename

    def fail(path, target):
        if path.parent.name.startswith(".support.polyglue-"):
            raise OSError("disk full")

        return rename(path, target)

    if recovered:
        assert main(["support", "--config", str(config)]) == 0

    before = contents(folder)
    monkeypatch.setattr(support_folder.Path, "rename", fail)
    assert main(["support", "--config", str(config)]) == 1
    assert "OUTPUT_WRITE" in capsys.readouterr().err
    assert contents(folder) == before and folder.exists() == recovered


@pytest.mark.parametrize(
    ("settings", "targets", "code"),
    [("{support: ../support}", "{cpp: {}}", "CONFIG_PATH"), ("{support: modules/cart/generated/cpp}", "{cpp: {}}", "OUTPUT_PATH"), ("{support: modules/cart}", "{cpp: {}}", "OUTPUT_PATH"), ("{output: out, support: out/cart}", "{cpp: {}}", "OUTPUT_PATH"), ("{support: modules/support}", "{}", "TARGET_REQUIRED")],
)
def test_the_place_of_the_support_is_checked(tmp_path, capsys, settings, targets, code):
    assert main(["support", "--config", str(project(tmp_path, settings, targets))]) == 1
    assert code in capsys.readouterr().err
    assert not any(tmp_path.rglob("abi.h"))


def test_a_symlink_never_leads_the_support_elsewhere(tmp_path, capsys):
    config = project(tmp_path)
    (tmp_path / "elsewhere").mkdir()
    (tmp_path / "modules/support").symlink_to(tmp_path / "elsewhere")
    assert main(["support", "--config", str(config)]) == 1
    assert "OUTPUT_PATH" in capsys.readouterr().err

    (tmp_path / "modules/support").unlink()
    (tmp_path / ".polyglue.lock").symlink_to(tmp_path / "elsewhere/lock")
    assert main(["support", "--config", str(config)]) == 1
    assert "The output lock cannot be a symlink" in capsys.readouterr().err
    assert not any((tmp_path / "elsewhere").iterdir())


def test_two_runs_at_once_do_not_mix(tmp_path, capsys):
    config = project(tmp_path)

    with output_lock(tmp_path):
        assert main(["support", "--config", str(config)]) == 1

    assert "OUTPUT_BUSY" in capsys.readouterr().err


@pytest.mark.parametrize(("settings", "folder"), [("{name: shop}", "generated/support"), ("{output: out}", "out/support")])
def test_the_support_has_a_default_folder(tmp_path, settings, folder):
    assert main(["support", "--config", str(project(tmp_path, settings))]) == 0
    assert (tmp_path / folder / "c/include/polyglue/abi.h").is_file()


# The app versions the support and the generated code, so a run that would mix two versions stops before it writes.
@pytest.mark.parametrize("command", ["generate", "validate"])
def test_generation_needs_the_support_of_the_same_version_targets_and_binary(tmp_path, capsys, command):
    config = project(tmp_path)
    assert main([command, "--config", str(config)]) == 1
    assert f"Run polyglue support --config {config.as_posix()}" in capsys.readouterr().err

    assert main(["support", "--config", str(config)]) == 0
    assert main([command, "--config", str(config)]) == 0

    module = tmp_path / "modules/cart/module.yaml"
    module.write_text(module.read_text(encoding="utf-8").replace("kotlin: {}", "kotlin: {}, python: {}"), encoding="utf-8")
    assert main([command, "--config", str(config)]) == 1
    assert "SUPPORT_FOLDER" in capsys.readouterr().err

    assert main(["support", "--config", str(config)]) == 0
    config.write_text(config.read_text(encoding="utf-8").replace("name: shop", "name: store"), encoding="utf-8")
    assert main([command, "--config", str(config)]) == 1
    assert "SUPPORT_FOLDER" in capsys.readouterr().err

    assert main(["support", "--config", str(config)]) == 0
    assert main([command, "--config", str(config), "--target", "dart"]) == 1
    assert "no module declares dart" in capsys.readouterr().err
