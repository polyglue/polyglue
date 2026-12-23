import json
from pathlib import Path

import pytest
from generated_files import body
from native_headers import read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHELF = "record Book { title: string; pages: int32; } enum Genre { Novel = 1, Poetry = 2 } flags Mark { Signed = 1, Rare = 2 } interface Reader +dart { read(book: Book): int32; } interface Archive +cpp { find(title: string): Result<Book, Genre>; }"
BOOKCLUB = "import shelf.{Book, Genre, Mark, Reader}; record Loan { book: Book; genre: Genre; marks: Mark; extras: list<Book>; spare: optional<Book>; } interface Desk +cpp { static create(): Desk; lend(loan: Loan): Loan; read(reader: Reader, book: Book): int32; }"


def module(root: Path, name: str, source: str, dart: str, dependencies: str = "") -> None:
    (root / name).mkdir(parents=True)
    (root / name / f"{name}.idl").write_text(source, encoding="utf-8")
    (root / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{dependencies}targets: {{dart: {dart}}}\n", encoding="utf-8")


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def test_an_importing_dart_package_uses_its_dependency_package_and_the_shared_support(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "bookclub", BOOKCLUB, "{package: app_bookclub}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    (tmp_path / "polyglue.yaml").write_text("modules: [shelf/module.yaml, bookclub/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")
    shelf = tmp_path / "shelf/generated/dart"
    bookclub = tmp_path / "bookclub/generated/dart"
    shelf.parent.mkdir()
    bookclub.parent.mkdir()

    compiler.generate("dart", shelf, module=("shelf",))
    compiler.generate("dart", bookclub, module=("bookclub",))

    assert read(shelf / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../dart-support\n")
    assert "name: polyglue_support" in read(shelf / "dart-support/pubspec.yaml")
    assert read(bookclub / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../../../../shelf/generated/dart/dart-support\n  app_shelf:\n    path: ../../../../shelf/generated/dart/dart\n")
    assert not (bookclub / "dart-support").exists()
    assert not any(name.startswith("dart-support/") for name in json.loads(read(bookclub / "polyglue-manifest.json"))["files"])

    loan = read(bookclub / "dart/lib/src/bookclub_loan.dart")
    assert "import 'package:app_shelf/src/shelf_book.dart';" in loan
    assert "import 'package:app_shelf/src/shelf_genre.dart';" in loan
    adapter = read(bookclub / "dart/lib/src/bookclub_desk_adapter.dart")
    assert "import 'package:app_shelf/src/shelf_reader_adapter.dart';" in adapter
    bindings = read(bookclub / "dart/lib/src/service_registry.dart")
    assert "'polyglue_dart_check_contract_shelf': [" in bindings and "'polyglue_dart_check_contract_bookclub': [" in bindings

    glue = read(bookclub / "bookclub-dart.cpp")
    assert '#include "bookclub.h"' in glue
    assert "polyglue_dart_check_contract_bookclub(std::uint64_t first" in glue and "polyglue_dart_check_contract_shelf" not in glue
    assert "shelf_book" in glue
    assert "<app/shelf/shelf.h>" in read_header(bookclub / "bookclub.h")
    assert "polyglue_dart_check_contract_shelf(std::uint64_t first" in read(shelf / "shelf-dart.cpp")


def test_a_chain_of_dart_modules_reaches_the_support_package_of_its_root(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "bookclub", BOOKCLUB, "{package: app_bookclub, include_prefix: app/bookclub}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    module(tmp_path, "branch", "import bookclub.Loan; interface Counter +cpp { count(loan: Loan): int32; }", "{output: out/dart}", "dependencies: {bookclub: {path: ../bookclub/module.yaml}}\n")
    compiler = Compiler.from_file(tmp_path / "branch/module.yaml")
    output = tmp_path / "elsewhere/branch"
    output.parent.mkdir()

    compiler.generate("dart", output)

    pubspec = read(output / "dart/pubspec.yaml")
    assert "polyglue_support:\n    path: ../../../shelf/generated/dart/dart-support\n" in pubspec
    assert "branch" in pubspec and "app_bookclub:\n    path: ../../../bookclub/generated/dart/dart\n" in pubspec
    assert "app_shelf" not in pubspec
    assert "'polyglue_dart_check_contract_shelf'" in read(output / "dart/lib/src/service_registry.dart")
    assert compiler.validate("dart").module == ("branch",)


def test_dart_dependencies_must_share_one_support_package(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "tools", "record Tool { name: string; }", "{package: app_tools, include_prefix: app/tools}")
    module(tmp_path, "kit", "import shelf.Book; import tools.Tool; record Kit { book: Book; tool: Tool; }", "{}", "dependencies: {shelf: {path: ../shelf/module.yaml}, tools: {path: ../tools/module.yaml}}\n")

    with pytest.raises(SemanticError, match="different support packages") as raised:
        Compiler.from_file(tmp_path / "kit/module.yaml").validate("dart")

    assert raised.value.code == "DART_SUPPORT"


def test_every_dart_module_of_a_project_uses_one_support_package(tmp_path):
    module(tmp_path, "shop", "record Product { name: string; } interface Cart +cpp { static create(): Cart; count(): int32; }", "{package: shop}")
    module(tmp_path, "catalog", "record Details { name: string; } interface Catalog +cpp { static shared(): Catalog; find(id: int64): Details; }", "{package: catalog}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: shop}\nmodules: [shop/module.yaml, catalog/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")

    for name in (("shop",), ("catalog",)):
        compiler.generate("dart", compiler.prepare_output("dart", name), module=name)

    assert read(tmp_path / "catalog/generated/dart/dart-support/pubspec.yaml").startswith("# Generated")
    assert not (tmp_path / "shop/generated/dart/dart-support").exists()
    assert "polyglue_support:\n    path: ../../../../catalog/generated/dart/dart-support\n" in read(tmp_path / "shop/generated/dart/dart/pubspec.yaml")
    assert "polyglue_support:\n    path: ../dart-support\n" in read(tmp_path / "catalog/generated/dart/dart/pubspec.yaml")


def test_a_new_owner_of_the_support_package_reaches_every_module(tmp_path):
    for name in ("shop", "audio", "account"):
        module(tmp_path, name, "record Entry { name: string; }", "{}")

    project = tmp_path / "polyglue.yaml"

    for names in (("shop", "audio"), ("shop", "audio", "account")):
        project.write_text(f"project: {{name: app}}\nmodules: [{', '.join(f'{name}/module.yaml' for name in names)}]\n", encoding="utf-8")
        compiler = Compiler.from_file(project)
        compiler.generate("dart", compiler.prepare_output("dart", ("shop",)), module=("shop",))

    # No input of the shop module changed, but its package names the folder of the first module.
    assert "path: ../../../../account/generated/dart/dart-support\n" in read(tmp_path / "shop/generated/dart/dart/pubspec.yaml")


def test_the_project_support_package_lists_the_script_of_every_dart_web_module(tmp_path):
    module(tmp_path, "atlas", "record Place { name: string; }", "{package: atlas, include_prefix: atlas, web: true}")
    module(tmp_path, "journal", "import atlas.Place; record Visit { place: Place; }", "{package: journal, web: true}", "dependencies: {atlas: {path: ../atlas/module.yaml}}\n")
    module(tmp_path, "native", "record Stamp { day: int32; }", "{package: native}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: journal}\nmodules: [atlas/module.yaml, journal/module.yaml, native/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")

    for name in (("atlas",), ("journal",), ("native",)):
        compiler.generate("dart", compiler.prepare_output("dart", name), module=name)

    # PolyGlue.load imports every script before the first call, because a Dart Web call cannot wait for an import.
    assert "const Map<String, String> polyglueScripts = {'atlas': 'atlas', 'journal': 'journal'};" in read(tmp_path / "atlas/generated/dart/dart-support/lib/polyglue_binary.dart")


def test_dart_names_generic_instances_after_their_c_names_and_aliases_them(tmp_path):
    source = "record Box<T> { item: T; count: int32; } specialize Box<string> as TextBox; record Holder { text: TextBox; boxes: list<Box<int32>>; } interface Store +cpp { swap(box: Box<int32>): Box<int32>; hold(holder: Holder): Holder; }"
    module(tmp_path, "kit", source, "{}")
    output = tmp_path / "bundle"

    Compiler.from_file(tmp_path / "kit/module.yaml").generate("dart", output)

    barrel = read(output / "dart/lib/kit.dart")
    assert "export 'src/kit_box_int32.dart' show BoxInt32;" in barrel
    assert "export 'src/kit_text_box.dart';" in barrel
    assert body(read(output / "dart/lib/src/kit_text_box.dart")) == "import 'kit_box_string.dart';\n\n/// The `specialize` name of BoxString.\ntypedef TextBox = BoxString;\n"
    assert "final class BoxInt32 {" in read(output / "dart/lib/src/kit_box_int32.dart")
    assert "List<BoxInt32> boxes" in read(output / "dart/lib/src/kit_holder.dart")
