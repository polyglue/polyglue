import json
from pathlib import Path

import pytest

from polyglue import publication
from polyglue.cli import main
from polyglue.generated_bundle import GeneratedBundle
from polyglue.semantic_error import SemanticError

CART = "record First { id: uint64; } record Second { id: uint64; }"


def project(root: Path, targets: str = "{c: {}, cpp: {}}") -> Path:
    for name in ("cart", "stock"):
        folder = root / "modules" / name
        folder.mkdir(parents=True)
        (folder / f"{name}.idl").write_text(CART, encoding="utf-8")
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\ntargets: {targets}\n", encoding="utf-8")

    (root / "polyglue.yaml").write_text("project: {name: shop, support: modules/support}\nmodules: [modules/cart/module.yaml, modules/stock/module.yaml]\n", encoding="utf-8")
    assert main(["support", "--config", str(root / "polyglue.yaml")]) == 0
    return root / "polyglue.yaml"


def generate(config: Path, *options: str) -> int:
    return main(["generate", "--config", str(config), *options])


def bundles(root: Path) -> dict:
    return json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]


def tree(root: Path) -> dict[str, bytes]:
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in root.rglob("*") if path.is_file() and "support" not in path.parts}


def test_a_project_has_one_manifest_and_its_modules_hold_only_code(tmp_path):
    config = project(tmp_path)
    assert generate(config) == 0

    assert set(bundles(tmp_path)) == {"cart", "stock"} and set(bundles(tmp_path)["cart"]) == {"c", "cpp"}
    assert bundles(tmp_path)["cart"]["cpp"]["output"] == "modules/cart/generated"
    assert {path.name for path in tmp_path.iterdir()} == {".polyglue.lock", "modules", "polyglue-manifest.json", "polyglue.yaml"}
    assert {path.suffix for path in (tmp_path / "modules/cart/generated").rglob("*") if path.is_file()} == {".h", ".hpp"}
    assert str(tmp_path) not in (tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8")

    # A run that changes nothing writes nothing.
    stamp = (tmp_path / "polyglue-manifest.json").stat().st_mtime_ns
    assert generate(config) == 0
    assert (tmp_path / "polyglue-manifest.json").stat().st_mtime_ns == stamp


def test_a_file_the_idl_no_longer_produces_leaves_once_no_target_needs_it(tmp_path):
    config = project(tmp_path)
    assert generate(config) == 0
    folder = tmp_path / "modules/cart/generated"
    (tmp_path / "modules/cart/cart.idl").write_text("record Second { id: uint64; }", encoding="utf-8")

    # The C target still lists the headers of C and C++, so generating C++ alone keeps them.
    assert generate(config, "--module", "cart", "--target", "cpp") == 0
    assert (folder / "cpp/cart/First.hpp").is_file() and (folder / "c/cart/first.h").is_file()

    assert generate(config) == 0
    assert not (folder / "cpp/cart/First.hpp").exists() and not (folder / "c/cart/first.h").exists() and (folder / "c/cart/second.h").is_file()
    assert (tmp_path / "modules/stock/generated/c/stock/first.h").is_file()


def test_a_complete_run_removes_the_code_of_a_module_a_target_and_a_folder_that_left(tmp_path):
    config = project(tmp_path)
    assert generate(config) == 0
    (tmp_path / "modules/cart/module.yaml").write_text("module: {name: cart}\nsources: [cart.idl]\ntargets: {cpp: {output: own}}\n", encoding="utf-8")
    config.write_text(config.read_text(encoding="utf-8").replace(", modules/stock/module.yaml", ""), encoding="utf-8")
    assert generate(config) == 0

    assert not (tmp_path / "modules/stock/generated").exists() and not (tmp_path / "modules/cart/generated").exists()
    assert (tmp_path / "modules/cart/own/cpp/cart/First.hpp").is_file() and not (tmp_path / "modules/cart/own/c").exists()


def test_an_edited_file_changes_or_leaves_only_with_authorization(tmp_path, capsys):
    config = project(tmp_path)
    assert generate(config) == 0
    header = tmp_path / "modules/cart/generated/c/cart/first.h"
    header.write_text(header.read_text(encoding="utf-8") + "// Mine\n", encoding="utf-8")
    before = tree(tmp_path)

    assert generate(config) == 1
    assert "OUTPUT_MODIFIED" in capsys.readouterr().err and tree(tmp_path) == before

    source = tmp_path / "modules/cart/cart.idl"
    source.write_text("record Second { id: uint64; }", encoding="utf-8")
    assert generate(config) == 1
    error = capsys.readouterr().err
    assert "OUTPUT_RETIRED" in error and str(header) in error and header.read_text(encoding="utf-8").endswith("// Mine\n")

    assert generate(config, "--overwrite-owned") == 0
    assert not header.exists()


def test_a_file_of_the_app_is_never_replaced_and_never_stops_a_run_elsewhere(tmp_path, capsys):
    config = project(tmp_path)
    folder = tmp_path / "modules/cart/generated/c/cart"
    folder.mkdir(parents=True)
    (folder / ".DS_Store").write_bytes(b"finder")
    (folder / "first.h").write_text("mine", encoding="utf-8")
    assert generate(config) == 1
    error = capsys.readouterr().err
    assert "OUTPUT_UNOWNED" in error and str(folder / "first.h") in error
    assert (folder / "first.h").read_text(encoding="utf-8") == "mine" and not (tmp_path / "polyglue-manifest.json").exists()

    # A deleted manifest is made again from files that still hold what PolyGlue writes.
    (folder / "first.h").unlink()
    assert generate(config) == 0
    (tmp_path / "polyglue-manifest.json").unlink()
    assert generate(config) == 0
    assert (folder / ".DS_Store").read_bytes() == b"finder"


# One broken module leaves the code of the others as it was, because every module is rendered before the first file changes.
def test_a_failure_in_one_module_leaves_the_whole_project_as_it_was(tmp_path):
    config = project(tmp_path)
    assert generate(config) == 0
    before = tree(tmp_path / "modules/cart/generated")
    (tmp_path / "modules/cart/cart.idl").write_text("record Added { id: uint64; }", encoding="utf-8")
    (tmp_path / "modules/stock/stock.idl").write_text("record Constants { id: int32; } const Limit: int32 = 3;", encoding="utf-8")

    assert generate(config) == 1
    assert tree(tmp_path / "modules/cart/generated") == before


@pytest.mark.parametrize("failing", [1, 3, 6])
def test_a_failed_write_puts_every_file_back(tmp_path, monkeypatch, capsys, failing):
    config = project(tmp_path)
    assert generate(config) == 0
    before = tree(tmp_path)
    (tmp_path / "modules/cart/cart.idl").write_text("record Second { id: int32; } record Third { id: int32; }", encoding="utf-8")
    replace = publication.replace
    calls = []

    def fail(source, target):
        calls.append(target)

        if len(calls) == failing:
            raise OSError("disk full")

        replace(source, target)

    monkeypatch.setattr(publication, "replace", fail)
    assert generate(config) == 1
    monkeypatch.undo()
    after = tree(tmp_path)

    assert "OUTPUT_WRITE" in capsys.readouterr().err
    assert {name: contents for name, contents in after.items() if name != "modules/cart/cart.idl"} == {name: contents for name, contents in before.items() if name != "modules/cart/cart.idl"}


# A process that dies while it writes leaves files with new contents and a manifest that names them, so the next run owns them.
def test_a_run_that_died_while_writing_is_finished_by_the_next_one(tmp_path, monkeypatch):
    config = project(tmp_path)
    assert generate(config) == 0
    (tmp_path / "modules/cart/cart.idl").write_text("record First { id: int32; } record Second { id: int32; }", encoding="utf-8")
    replace = publication.replace
    calls = []

    def die(source, target):
        calls.append(target)

        if len(calls) == 4:
            raise KeyboardInterrupt

        replace(source, target)

    monkeypatch.setattr(publication, "replace", die)

    with pytest.raises(KeyboardInterrupt):
        generate(config)

    monkeypatch.undo()
    assert "pending" in json.loads((tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert generate(config) == 0
    assert "pending" not in json.loads((tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "int32_t id" in (tmp_path / "modules/cart/generated/c/cart/first.h").read_text(encoding="utf-8")


@pytest.mark.parametrize(
    "damage", ["{", "[]", '{"format": 1}', '{"format": 2, "bundles": []}', '{"format": 2, "bundles": {}, "pending": {"a": "b"}}', '{"format": 2, "bundles": {"cart": {"c": {"output": ".", "files": {"../../escape.h": "' + "0" * 64 + '"}}}}}', '{"format": 2, "bundles": {"cart": {"c": {"files": {}}}}}']
)
def test_a_damaged_manifest_is_never_trusted(tmp_path, capsys, damage):
    config = project(tmp_path)
    (tmp_path / "polyglue-manifest.json").write_text(damage, encoding="utf-8")
    assert generate(config) == 1
    assert "OUTPUT_UNOWNED" in capsys.readouterr().err
    assert (tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8") == damage


# The manifest is a file anybody can edit, so an output that leads outside the project deletes nothing there.
def test_a_manifest_never_deletes_files_outside_the_project(tmp_path):
    config = project(tmp_path / "project")
    outside = tmp_path / "outside"
    outside.mkdir()
    (outside / "keep.h").write_text("keep", encoding="utf-8")
    digest = publication.sha256(b"keep").hexdigest()
    (tmp_path / "project/polyglue-manifest.json").write_text(json.dumps({"format": 2, "bundles": {"cart": {"c": {"output": "../outside", "files": {"keep.h": digest}}}}}), encoding="utf-8")

    assert generate(config) == 1
    assert (outside / "keep.h").is_file()


@pytest.mark.parametrize("place", ["modules/cart/generated", "modules/cart/generated/c", "modules/cart/generated/c/cart/first.h", "polyglue-manifest.json"])
def test_a_symlink_never_leads_the_output_elsewhere(tmp_path, capsys, place):
    config = project(tmp_path / "project")
    outside = tmp_path / "outside"
    outside.mkdir()
    link = tmp_path / "project" / place
    link.parent.mkdir(parents=True, exist_ok=True)
    link.symlink_to(outside)

    assert generate(config) == 1
    assert "OUTPUT_PATH" in capsys.readouterr().err
    assert not any(outside.iterdir())


def test_a_folder_in_the_place_of_a_file_or_a_file_in_the_place_of_a_folder_stops_the_run(tmp_path, capsys):
    config = project(tmp_path)
    blocked = tmp_path / "modules/cart/generated/c/cart/first.h"
    blocked.mkdir(parents=True)
    assert generate(config) == 1
    assert "A generated file must be a regular file" in capsys.readouterr().err

    blocked.rmdir()
    blocked.parent.rmdir()
    blocked.parent.write_text("file", encoding="utf-8")
    assert generate(config) == 1
    assert "Output directories must be real directories" in capsys.readouterr().err


@pytest.mark.parametrize("output", ["missing/out", "file"])
def test_an_explicit_output_needs_a_usable_folder(tmp_path, capsys, output):
    config = project(tmp_path)
    (tmp_path / "file").write_text("file", encoding="utf-8")
    assert generate(config, "--module", "cart", "--target", "c", "--output", str(tmp_path / output)) == 1
    assert "OUTPUT_PATH" in capsys.readouterr().err

    # An explicit folder has a manifest of its own, so it never touches the one of the project.
    assert generate(config, "--module", "cart", "--target", "c", "--output", str(tmp_path / "alone")) == 0
    assert set(bundles(tmp_path / "alone")) == {"cart"} and not (tmp_path / "polyglue-manifest.json").exists()


# A file that cannot be put back keeps the manifest that names its new contents, so the next run still owns it.
def test_a_file_that_cannot_be_put_back_stays_owned(tmp_path, monkeypatch):
    config = project(tmp_path)
    assert generate(config) == 0
    header = tmp_path / "modules/cart/generated/c/cart/first.h"
    (tmp_path / "modules/cart/cart.idl").write_text("record First { id: int32; } record Second { id: int32; }", encoding="utf-8")
    replace = publication.replace
    write_bytes = Path.write_bytes
    failed = []

    def fail(source, target):
        if header.exists() and b"int32_t id" in header.read_bytes():
            failed.append(target)
            raise OSError("disk full")

        replace(source, target)

    def refuse(path, contents):
        if failed and path == header:
            raise OSError("disk full")

        return write_bytes(path, contents)

    monkeypatch.setattr(publication, "replace", fail)
    monkeypatch.setattr(publication.Path, "write_bytes", refuse)
    assert generate(config) == 1
    monkeypatch.undo()

    assert b"int32_t id" in header.read_bytes() and "pending" in json.loads((tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert generate(config) == 0


def test_two_targets_cannot_write_different_contents_to_one_file(tmp_path):
    folder = tmp_path / "generated"
    bundles = tuple(GeneratedBundle(("shop",), target, folder, {"c/shop/cart.h": contents}, {}) for target, contents in (("c", b"one"), ("cpp", b"two")))

    with pytest.raises(SemanticError, match="Two targets write different contents"):
        publication.Publication.publish(tmp_path, bundles)

    assert not folder.exists()


def test_an_output_folder_that_cannot_be_created_fails_with_its_path(tmp_path):
    with pytest.raises(SemanticError, match="Could not create the output folder"):
        publication.Publication.publish(tmp_path / "missing/out", ())


# A run that dies before its last write leaves the new files and the manifest that names them as pending.
def interrupt(config: Path, monkeypatch) -> None:
    write = publication.Publication.write

    def fail(path, contents):
        if path.name == "polyglue-manifest.json" and "pending" not in json.loads(contents):
            raise OSError("The run stopped")

        write(path, contents)

    with monkeypatch.context() as patch:
        patch.setattr(publication.Publication, "write", staticmethod(fail))
        patch.setattr(publication.Publication, "restore", lambda *_: None)
        assert generate(config) == 1


def test_the_files_of_an_interrupted_run_stay_owned(tmp_path, monkeypatch):
    config = project(tmp_path)
    assert generate(config) == 0
    idl = tmp_path / "modules/stock/stock.idl"
    header = tmp_path / "modules/stock/generated/c/stock/extra.h"
    idl.write_text(CART + " record Extra { id: int32; }", encoding="utf-8")
    interrupt(config, monkeypatch)
    assert header.is_file()

    # A run of another module keeps the pending files in the manifest, so a later run can still replace them.
    assert generate(config, "--module", "cart") == 0
    assert "modules/stock/generated/c/stock/extra.h" in json.loads((tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8"))["pending"]
    idl.write_text(CART + " record Extra { id: uint64; }", encoding="utf-8")
    assert generate(config) == 0
    assert "uint64_t id" in header.read_text(encoding="utf-8")
    assert "pending" not in json.loads((tmp_path / "polyglue-manifest.json").read_text(encoding="utf-8"))


def test_a_full_run_removes_what_an_interrupted_one_left(tmp_path, monkeypatch):
    config = project(tmp_path)
    assert generate(config) == 0
    before = tree(tmp_path)
    idl = tmp_path / "modules/stock/stock.idl"
    idl.write_text(CART + " record Extra { id: int32; }", encoding="utf-8")
    interrupt(config, monkeypatch)
    idl.write_text(CART, encoding="utf-8")

    assert generate(config) == 0
    assert tree(tmp_path) == before


def test_a_module_outside_the_project_leaves_no_old_output(tmp_path, capsys):
    config = project(tmp_path / "app")
    library = tmp_path / "library"
    library.mkdir()
    (library / "library.idl").write_text(CART, encoding="utf-8")
    module = library / "module.yaml"
    module.write_text("module: {name: library}\nsources: [library.idl]\ntargets: {c: {}}\n", encoding="utf-8")
    text = config.read_text(encoding="utf-8")
    config.write_text(text.replace("modules/stock/module.yaml]", "modules/stock/module.yaml, ../library/module.yaml]"), encoding="utf-8")
    assert generate(config) == 0 and (library / "generated/c/library/first.h").is_file()

    module.write_text("module: {name: library}\nsources: [library.idl]\ntargets: {c: {output: code}}\n", encoding="utf-8")
    assert generate(config) == 0
    assert (library / "code/c/library/first.h").is_file() and not (library / "generated").exists()

    # Without the module, nothing says that its folder still belongs to the project.
    config.write_text(text, encoding="utf-8")
    assert generate(config) == 1
    assert "it is outside the project" in capsys.readouterr().err and (library / "code/c/library/first.h").is_file()


def test_two_modules_cannot_replace_the_files_of_each_other_in_one_output(tmp_path, capsys):
    config = project(tmp_path, "{objc: {}}")
    output = tmp_path / "out"
    assert generate(config, "--module", "cart", "--target", "objc", "--output", str(output)) == 0
    before = tree(output)

    assert generate(config, "--module", "stock", "--target", "objc", "--output", str(output)) == 1
    assert "The modules cart and stock write different contents" in capsys.readouterr().err
    assert tree(output) == before


def test_a_module_whose_name_only_changes_its_case_renames_its_folder(tmp_path):
    (tmp_path / "kit.idl").write_text("record Money { id: int32; }", encoding="utf-8")
    config = tmp_path / "module.yaml"

    for name in ("Kit", "kit"):
        config.write_text(f"module: {{name: {name}}}\nsources: [kit.idl]\ntargets: {{c: {{}}, cpp: {{}}}}\n", encoding="utf-8")
        assert main(["support", "--config", str(config)]) == 0
        assert generate(config) == 0
        assert [path.name for path in (tmp_path / "generated/cpp").iterdir()] == [name]


def test_a_bundle_another_run_dropped_is_not_reused(tmp_path):
    with pytest.raises(SemanticError, match="Another run changed the generated code"):
        publication.Publication.publish(tmp_path, (GeneratedBundle(("shop",), "c", tmp_path / "generated"),))


# The C++ files of a module exist once, so nothing in them follows the names of another target.
def test_targets_with_different_names_share_the_same_cpp_files(tmp_path):
    (tmp_path / "shop.idl").write_text('@cpp.name("AppStore")\ninterface Store +cpp { static create(): Store; static async open(): Store; size(): int32; }', encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text('module: {name: shop}\nsources: [shop.idl]\nnaming: {types: {suffix: Model}}\ntargets: {cpp: {naming: {types: {suffix: ""}}}, kotlin: {naming: {types: {prefix: K}}}, swift: {}, python: {}}\n', encoding="utf-8")

    assert main(["support", "--config", str(config)]) == 0
    assert generate(config) == 0
