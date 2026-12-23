import json
from hashlib import sha256
from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.cli import main
from polyglue.compiler import Compiler
from polyglue.generation_inputs import GenerationInputs
from polyglue.output_inventory import OutputInventory
from polyglue.semantic_error import SemanticError

SOURCE = "record Box<T> { value: T; } specialize Box<int32> as IntBox; private specialize Box<Box<int32>> as Nested; record Holder { box: IntBox; } interface Store { read(): Holder; async load(): Holder; }"


def module(root: Path, source: str = SOURCE, targets: str = "{c: {}, cpp: {}}") -> Path:
    root.mkdir(parents=True, exist_ok=True)
    config = root / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [main.idl]\ntargets: {targets}\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return config


def manifest(root: Path) -> dict:
    return json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))


def forbid_render(monkeypatch) -> None:
    def render(*arguments):
        raise AssertionError("reused output must not render")

    monkeypatch.setattr(Compiler, "render", render)


@pytest.mark.parametrize(("source", "message"), [("record Con { id: int32; }", "reserved file name con.h"), ("interface Store { read(): int32; } record Storebinding { id: int32; }", "differ only by case")])
def test_validate_plans_the_output_inventory_without_writing(tmp_path, source, message):
    config = module(tmp_path / "module", source, "{kotlin: {}}")
    before = sorted(path.name for path in (tmp_path / "module").iterdir())

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("kotlin")

    assert raised.value.code == "OUTPUT_INVENTORY"
    assert message in str(raised.value)
    assert sorted(path.name for path in (tmp_path / "module").iterdir()) == before
    assert main(["validate", "--config", str(config)]) == 1


def test_the_manifest_records_inputs_identities_and_capabilities_with_relative_paths(tmp_path):
    config = module(tmp_path / "module")
    root = tmp_path / "out"
    Compiler.from_file(config).generate("cpp", root)
    document = manifest(root)
    text = (root / "polyglue-manifest.json").read_text(encoding="utf-8")

    assert document["declared_targets"] == ["c", "cpp"]
    assert len(document["input_fingerprint"]) == 64 and len(document["public_api"]) == 64
    assert document["abi"] == sha256((root / "polyglue-abi.json").read_bytes()).hexdigest()
    assert document["support"]["files"] == sum(1 for name in document["files"] if name.startswith("support/"))
    assert document["generic_owners"] == {
        "demo.Box<int32>": {"definition": "demo.Box", "owner": "demo", "arguments": ["int32"], "c_name": "demo_box_int32", "specializations": {"IntBox": "public"}},
        "demo.Box<demo.Box<int32>>": {"definition": "demo.Box", "owner": "demo", "arguments": ["demo.Box<int32>"], "c_name": "demo_box_box_int32", "specializations": {"Nested": "private"}},
    }
    assert document["capabilities"] == {"calls": ["async", "sync"], "types": ["generics", "interfaces", "records"]}
    assert document["retired"] == {}
    assert str(tmp_path) not in text

    (tmp_path / "module/main.idl").write_text(SOURCE.replace("value: T", "content: T"), encoding="utf-8")
    Compiler.from_file(config).generate("cpp", root)

    assert manifest(root)["public_api"] != document["public_api"]


def test_unchanged_inputs_reuse_the_output_and_any_input_change_renders_again(tmp_path, monkeypatch):
    config = module(tmp_path / "module")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    generated = compiler.generate("cpp", root)
    header = root / "demo.hpp"
    stamp = header.stat().st_mtime_ns

    with monkeypatch.context() as patch:
        forbid_render(patch)
        assert set(compiler.generate("cpp", root)) == set(generated)

    assert header.stat().st_mtime_ns == stamp

    templates = tmp_path / "module/templates"
    templates.mkdir()
    (templates / "native").mkdir()
    (templates / "native/enums.h.jinja").write_text("{# polyglue render-model 1 #}\n/* Custom enums. */\n{% include 'builtin/native/enums.h.jinja' %}", encoding="utf-8")
    config.write_text(config.read_text(encoding="utf-8").replace("cpp: {}", "cpp: {templates: {directory: templates}}"), encoding="utf-8")
    compiler.generate("cpp", root)
    customized = manifest(root)

    assert customized["templates"]["native/enums.h.jinja"]["source"] == "templates/native/enums.h.jinja"

    with monkeypatch.context() as patch:
        forbid_render(patch)
        compiler.generate("cpp", root)

    (templates / "native/enums.h.jinja").write_text("{# polyglue render-model 1 #}\n/* Changed enums. */\n{% include 'builtin/native/enums.h.jinja' %}", encoding="utf-8")
    compiler.generate("cpp", root)

    assert manifest(root)["input_fingerprint"] != customized["input_fingerprint"]
    assert "Changed enums" in read_header(root / "demo.h")


# Two builds of the same generator version can render different output, so a changed generator never reuses the output of the earlier one.
def test_a_changed_generator_renders_again(tmp_path, monkeypatch):
    config = module(tmp_path / "module")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", root)
    monkeypatch.setattr(GenerationInputs, "generator_identity", staticmethod(lambda: "0" * 64))
    forbid_render(monkeypatch)

    with pytest.raises(AssertionError, match="must not render"):
        compiler.generate("cpp", root)


def test_a_manifest_without_a_usable_fingerprint_renders_again(tmp_path):
    config = module(tmp_path / "module")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", root)
    original = manifest(root)

    for damaged in (dict(original, input_fingerprint=None), dict(original, templates=dict(original["templates"], **{"native/missing.jinja": {"source": "builtin/native/missing.jinja", "sha256": "0" * 64}}))):
        (root / "polyglue-manifest.json").write_text(json.dumps(damaged), encoding="utf-8")
        compiler.generate("cpp", root)

        assert manifest(root) == original


def test_a_source_outside_the_module_folder_generates_and_invalidates_the_output(tmp_path):
    config = module(tmp_path / "module")
    shared = tmp_path / "shared.idl"
    (config.parent / "main.idl").rename(shared)
    config.write_text(config.read_text(encoding="utf-8").replace("main.idl", "../shared.idl"), encoding="utf-8")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", root)
    first = manifest(root)["input_fingerprint"]
    shared.write_text(SOURCE + " enum Color { Red = 1, }", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", root)

    assert manifest(root)["input_fingerprint"] != first


def test_a_dependency_rename_invalidates_the_importing_plan(tmp_path, monkeypatch):
    domain = tmp_path / "domain"
    domain.mkdir()
    (domain / "module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets: {cpp: {include_prefix: app/domain}}\n", encoding="utf-8")
    (domain / "main.idl").write_text("record User { id: uint64; }", encoding="utf-8")
    app = tmp_path / "app"
    app.mkdir()
    config = app / "module.yaml"
    config.write_text("module: {name: app}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets: {cpp: {}}\n", encoding="utf-8")
    (app / "main.idl").write_text("import domain.User; interface Users { find(id: uint64): User; }", encoding="utf-8")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", root)
    first = manifest(root)

    with monkeypatch.context() as patch:
        forbid_render(patch)
        compiler.generate("cpp", root)

    (domain / "main.idl").write_text("record User { identifier: uint64; }", encoding="utf-8")
    compiler.generate("cpp", root)

    assert manifest(root)["input_fingerprint"] != first["input_fingerprint"]


def test_retired_files_stay_owned_until_an_explicit_cleanup_and_can_return(tmp_path):
    config = module(tmp_path / "module", "record First { id: uint64; } record Second { id: uint64; }", "{kotlin: {}}")
    root = tmp_path / "out"
    source = tmp_path / "module/main.idl"
    kotlin = root / "kotlin/demo"
    compiler = Compiler.from_file(config)
    compiler.generate("kotlin", root)
    source.write_text("record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("kotlin", root)
    retired = "kotlin/demo/First.kt"

    assert (kotlin / "First.kt").is_file() and retired in manifest(root)["retired"]

    compiler.generate("kotlin", root)
    assert retired in manifest(root)["retired"]

    source.write_text("record First { id: uint64; } record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("kotlin", root)
    assert retired in manifest(root)["files"] and manifest(root)["retired"] == {}

    source.write_text("record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("kotlin", root)
    (kotlin / "First.kt").unlink()
    compiler.generate("kotlin", root, cleanup_retired=True)
    assert manifest(root)["retired"] == {}

    source.write_text("record First { id: uint64; } record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("kotlin", root)
    source.write_text("record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("kotlin", root)

    assert main(["generate", "--config", str(config), "--output", str(root), "--cleanup-retired"]) == 0
    assert not (kotlin / "First.kt").exists() and manifest(root)["retired"] == {}


def test_an_inconsistent_retired_inventory_is_never_trusted(tmp_path):
    config = module(tmp_path / "module")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", root)
    original = manifest(root)
    name = next(iter(original["files"]))

    for retired in ({name: original["files"][name]}, {"../escape.h": "0" * 64}, {"a.h": "invalid"}):
        (root / "polyglue-manifest.json").write_text(json.dumps(dict(original, retired=retired)), encoding="utf-8")

        with pytest.raises(SemanticError) as raised:
            compiler.generate("cpp", root)

        assert raised.value.code == "OUTPUT_UNOWNED"


def test_windows_reserved_names_include_device_names_with_any_extension_and_trailing_dots():
    assert OutputInventory.reserved("COM1.h") and OutputInventory.reserved("nul") and OutputInventory.reserved("name.")
    assert not OutputInventory.reserved("console.h") and not OutputInventory.reserved("COM10.h")
