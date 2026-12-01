import json
from pathlib import Path

import pytest
from generated_files import body

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHELF = "record Book { title: string; pages: int32; } enum Genre { Novel = 1, Poetry = 2 } flags Mark { Signed = 1, Rare = 2 } interface Reader +dart { read(book: Book): int32; } interface Archive +cpp { find(title: string): Result<Book, Genre>; }"
LIBRARY = "import shelf.{Book, Genre, Mark, Reader}; record Loan { book: Book; genre: Genre; marks: Mark; extras: list<Book>; spare: optional<Book>; } interface Desk +cpp { static create(): Desk; lend(loan: Loan): Loan; read(reader: Reader, book: Book): int32; }"


def module(root: Path, name: str, source: str, dart: str, dependencies: str = "") -> None:
    (root / name).mkdir(parents=True)
    (root / name / f"{name}.idl").write_text(source, encoding="utf-8")
    (root / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{dependencies}targets: {{dart: {dart}}}\n", encoding="utf-8")


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def test_an_importing_dart_package_uses_its_dependency_package_and_the_shared_support(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "library", LIBRARY, "{package: app_library}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    (tmp_path / "polyglue.yaml").write_text("modules: [shelf/module.yaml, library/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")
    shelf = tmp_path / "shelf/generated/dart"
    library = tmp_path / "library/generated/dart"
    shelf.parent.mkdir()
    library.parent.mkdir()

    compiler.generate("dart", shelf, module=("shelf",))
    compiler.generate("dart", library, module=("library",))

    assert read(shelf / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../dart-support\n")
    assert "name: polyglue_support" in read(shelf / "dart-support/pubspec.yaml")
    assert read(library / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../../../../shelf/generated/dart/dart-support\n  app_shelf:\n    path: ../../../../shelf/generated/dart/dart\n")
    assert not (library / "dart-support").exists()
    assert not any(name.startswith("dart-support/") for name in json.loads(read(library / "polyglue-manifest.json"))["files"])

    loan = read(library / "dart/lib/src/polyglue_library_value_loan.dart")
    assert "import 'package:app_shelf/src/polyglue_shelf_value_book.dart';" in loan
    assert "import 'package:app_shelf/src/polyglue_shelf_enum_genre.dart';" in loan
    adapter = read(library / "dart/lib/src/polyglue_library_interface_desk_adapter.dart")
    assert "import 'package:app_shelf/src/polyglue_shelf_interface_reader_adapter.dart';" in adapter
    bindings = read(library / "dart/lib/src/native_bindings.dart")
    assert "'polyglue_dart_check_contract_shelf': [" in bindings and "'polyglue_dart_check_contract_library': [" in bindings

    glue = read(library / "polyglue-dart.cpp")
    assert '#include "polyglue-native.h"' in glue
    assert "polyglue_dart_check_contract_library(std::uint64_t first" in glue and "polyglue_dart_check_contract_shelf" not in glue
    assert "polyglue_shelf_value_book" in glue
    assert "<app/shelf/shelf.h>" in read(library / "polyglue-native.h")
    assert "polyglue_dart_check_contract_shelf(std::uint64_t first" in read(shelf / "polyglue-dart.cpp")


def test_a_chain_of_dart_modules_reaches_the_support_package_of_its_root(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "library", LIBRARY, "{package: app_library, include_prefix: app/library}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    module(tmp_path, "branch", "import library.Loan; interface Counter +cpp { count(loan: Loan): int32; }", "{output: out/dart}", "dependencies: {library: {path: ../library/module.yaml}}\n")
    compiler = Compiler.from_file(tmp_path / "branch/module.yaml")
    output = tmp_path / "elsewhere/branch"
    output.parent.mkdir()

    compiler.generate("dart", output)

    pubspec = read(output / "dart/pubspec.yaml")
    assert "polyglue_support:\n    path: ../../../shelf/generated/dart/dart-support\n" in pubspec
    assert "polyglue_generated_branch" in pubspec and "app_library:\n    path: ../../../library/generated/dart/dart\n" in pubspec
    assert "app_shelf" not in pubspec
    assert "'polyglue_dart_check_contract_shelf'" in read(output / "dart/lib/src/native_bindings.dart")
    assert compiler.validate("dart").module == ("branch",)


def test_dart_dependencies_must_share_one_support_package(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf, include_prefix: app/shelf}")
    module(tmp_path, "tools", "record Tool { name: string; }", "{package: app_tools, include_prefix: app/tools}")
    module(tmp_path, "kit", "import shelf.Book; import tools.Tool; record Kit { book: Book; tool: Tool; }", "{}", "dependencies: {shelf: {path: ../shelf/module.yaml}, tools: {path: ../tools/module.yaml}}\n")

    with pytest.raises(SemanticError, match="different support packages") as raised:
        Compiler.from_file(tmp_path / "kit/module.yaml").validate("dart")

    assert raised.value.code == "DART_SUPPORT"


def test_dart_names_generic_instances_after_their_c_names_and_aliases_them(tmp_path):
    source = "record Box<T> { item: T; count: int32; } specialize Box<string> as TextBox; record Holder { text: TextBox; boxes: list<Box<int32>>; } interface Store +cpp { swap(box: Box<int32>): Box<int32>; hold(holder: Holder): Holder; }"
    module(tmp_path, "kit", source, "{}")
    output = tmp_path / "bundle"

    Compiler.from_file(tmp_path / "kit/module.yaml").generate("dart", output)

    barrel = read(output / "dart/lib/polyglue_generated_kit.dart")
    assert "export 'src/polyglue_kit_value_box_int32.dart' show BoxInt32;" in barrel
    assert "export 'src/polyglue_kit_value_text_box.dart';" in barrel
    assert body(read(output / "dart/lib/src/polyglue_kit_value_text_box.dart")) == "import 'polyglue_kit_value_box_string.dart';\n\n/// The `specialize` name of BoxString.\ntypedef TextBox = BoxString;\n"
    assert "final class BoxInt32 {" in read(output / "dart/lib/src/polyglue_kit_value_box_int32.dart")
    assert "List<BoxInt32> boxes" in read(output / "dart/lib/src/polyglue_kit_value_holder.dart")
