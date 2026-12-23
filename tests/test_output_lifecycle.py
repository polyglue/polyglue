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


@pytest.mark.parametrize(("source", "message"), [("record Con { id: int32; }", "reserved file name con.h"), ("interface Store { read(): int32; } record Storebinding { id: int32; }", "differ only by case"), (f"record {'A' * 260} {{ id: int32; }}", "is longer than 255 characters")])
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


def dependent(root: Path, target: str, dependency: str, source: str) -> Path:
    settings = f"targets: {{{target}: {{}}}}\n"
    prefix = "" if target in ("swift", "python", "csharp") else "include_prefix: dep"
    owner = f"targets: {{cpp: {{include_prefix: dep}}, {target}: {{{prefix}}}}}\n" if target != "cpp" else "targets: {cpp: {include_prefix: dep}}\n"
    (root / "dep").mkdir(parents=True)
    (root / "app").mkdir()
    (root / "dep/module.yaml").write_text(f"module: {{name: dep}}\nsources: [dep.idl]\n{owner}", encoding="utf-8")
    (root / "dep/dep.idl").write_text(dependency, encoding="utf-8")
    (root / "app/module.yaml").write_text(f"module: {{name: app}}\nsources: [app.idl]\ndependencies: {{dep: {{path: ../dep/module.yaml}}}}\n{settings}", encoding="utf-8")
    (root / "app/app.idl").write_text(source, encoding="utf-8")
    return root / "app/module.yaml"


def bundle(root: Path) -> dict[str, bytes]:
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in root.rglob("*") if path.is_file()}


@pytest.mark.parametrize("target", ["cpp", "swift", "kotlin", "dart"])
def test_a_changed_constant_of_a_dependency_reaches_the_importing_output(tmp_path, target):
    config = dependent(tmp_path, target, "const Max: int32 = 100; record User { id: int32; }", "import dep.Max;\nimport dep.User;\nrecord Page { limit: int32 = Max; user: User; }")
    root = tmp_path / "out"
    Compiler.from_file(config).generate(target, root)
    (tmp_path / "dep/dep.idl").write_text("const Max: int32 = 777; record User { id: int32; }", encoding="utf-8")
    Compiler.from_file(config).generate(target, root)
    Compiler.from_file(config).generate(target, tmp_path / "new")

    assert bundle(root) == bundle(tmp_path / "new")
    assert any(b"777" in contents for name, contents in bundle(root).items() if name != "polyglue-manifest.json" and not name.startswith(("support/", "dart-support/")))


def test_a_changed_generic_record_of_a_dependency_reaches_its_instances(tmp_path):
    config = dependent(tmp_path, "cpp", "record Page<T> { items: list<T>; }", "import dep.Page;\nrecord User { id: int32; }\ninterface Users { find(): Page<User>; }")
    root = tmp_path / "out"
    Compiler.from_file(config).generate("cpp", root)
    (tmp_path / "dep/dep.idl").write_text("record Page<T> { items: list<T>; grandSum: int64; }", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", root)

    assert "grandSum" in (root / "app/page-user.hpp").read_text(encoding="utf-8")


def test_a_changed_descriptor_of_a_dependency_reaches_the_importing_output(tmp_path):
    config = dependent(tmp_path, "cpp", "record Point { x: float64; }", "import dep.Location;\ninterface Map { move(to: Location): Location; }")
    owner = tmp_path / "dep/module.yaml"
    owner.write_text(owner.read_text(encoding="utf-8") + "external_types: [location.yaml]\n", encoding="utf-8")
    descriptor = tmp_path / "dep/location.yaml"
    mapping = '{type: "host::Location", includes: ["location.hpp"], adapter: {type: "host::OldAdapter", includes: ["adapter.hpp"], to_representation: encode, from_representation: decode}}'
    descriptor.write_text(f'schema_version: 1\nname: Location\nversion: "1.0.0"\nrepresentation: dep.Point\nsemantics: value\nownership: value\ntargets:\n  cpp: {mapping}\n', encoding="utf-8")
    root = tmp_path / "out"
    Compiler.from_file(config).generate("cpp", root)
    descriptor.write_text(descriptor.read_text(encoding="utf-8").replace("OldAdapter", "NewAdapter"), encoding="utf-8")
    Compiler.from_file(config).generate("cpp", root)
    generated = (root / "app/map.hpp").read_text(encoding="utf-8")

    assert "NewAdapter" in generated and "OldAdapter" not in generated


def test_a_renamed_app_package_reaches_the_dart_output(tmp_path):
    config = module(tmp_path / "module", '@dart.implementation("Store")\ninterface Shop { open(): void; }', "{dart: {implementations: app/lib/shop.dart}}")
    library = tmp_path / "module/app/lib/shop.dart"
    library.parent.mkdir(parents=True)
    library.write_text("", encoding="utf-8")
    pubspec = tmp_path / "module/app/pubspec.yaml"
    pubspec.write_text("name: first\n", encoding="utf-8")
    root = tmp_path / "out"
    Compiler.from_file(config).generate("dart", root)
    pubspec.write_text("name: second\n", encoding="utf-8")
    Compiler.from_file(config).generate("dart", root)
    generated = b"".join(contents for name, contents in bundle(root).items() if name.startswith("dart/"))

    assert b"package:second/shop.dart" in generated and b"package:first/" not in generated


def test_a_source_that_changes_during_generation_is_generated_by_the_next_run(tmp_path, monkeypatch):
    config = module(tmp_path / "module", "record User { before: int32; }", "{c: {}}")
    root = tmp_path / "out"
    render = Compiler.render

    def edited(*arguments):
        (tmp_path / "module/main.idl").write_text("record User { after: int32; }", encoding="utf-8")
        return render(*arguments)

    with monkeypatch.context() as patch:
        patch.setattr(Compiler, "render", edited)
        Compiler.from_file(config).generate("c", root)

    assert "before" in read_header(root / "demo.h")

    Compiler.from_file(config).generate("c", root)

    assert "after" in read_header(root / "demo.h")


def test_an_edited_retired_file_is_replaced_only_with_authorization(tmp_path):
    both = "record First { id: uint64; } record Second { id: uint64; }"
    config = module(tmp_path / "module", both, "{c: {}}")
    source = tmp_path / "module/main.idl"
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    compiler.generate("c", root)
    source.write_text("record Second { id: uint64; }", encoding="utf-8")
    compiler.generate("c", root)
    retired = root / "demo/first.h"
    retired.write_text(retired.read_text(encoding="utf-8") + "// Mine\n", encoding="utf-8")
    source.write_text(both, encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        compiler.generate("c", root)

    assert raised.value.code == "OUTPUT_MODIFIED"
    assert retired.read_text(encoding="utf-8").endswith("// Mine\n")

    compiler.generate("c", root, overwrite_owned=True)

    assert "Mine" not in retired.read_text(encoding="utf-8")
    assert manifest(root)["retired"] == {}


def test_a_large_module_generates_and_is_reused(tmp_path, monkeypatch):
    config = module(tmp_path / "module", " ".join(f"record CustomerRecord{index} {{ id: int32; }}" for index in range(2500)), "{c: {}}")
    root = tmp_path / "out"
    compiler = Compiler.from_file(config)
    generated = compiler.generate("c", root)

    assert (root / "polyglue-manifest.json").stat().st_size > 262_144

    forbid_render(monkeypatch)

    assert set(compiler.generate("c", root)) == set(generated)
