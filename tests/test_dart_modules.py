from pathlib import Path

import pytest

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
    module(tmp_path, "shelf", SHELF, "{package: app_shelf}")
    module(tmp_path, "bookclub", BOOKCLUB, "{package: app_bookclub}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    (tmp_path / "polyglue.yaml").write_text("modules: [shelf/module.yaml, bookclub/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")
    shelf = compiler.output_folder("dart", ("shelf",))
    bookclub = compiler.output_folder("dart", ("bookclub",))

    compiler.generate("dart", shelf, module=("shelf",))
    compiler.generate("dart", bookclub, module=("bookclub",))

    assert (shelf, bookclub) == (tmp_path / "shelf/generated", tmp_path / "bookclub/generated")
    assert read(shelf / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../../../generated/support/dart\n")
    assert read(bookclub / "dart/pubspec.yaml").endswith("dependencies:\n  polyglue_support:\n    path: ../../../generated/support/dart\n  app_shelf:\n    path: ../../../shelf/generated/dart\n")

    loan = read(bookclub / "dart/lib/src/loan.dart")
    assert "import 'package:app_shelf/src/book.dart' show Book, BookCodec;" in loan and "import 'package:app_shelf/src/genre.dart' show Genre, GenreCodec;" in loan
    assert "import 'package:app_shelf/src/reader.dart' show Reader, ReaderCodec;" in read(bookclub / "dart/lib/src/desk.dart")

    # Each package checks the contract of its own module.
    module_name = "const module = Module('{0}', '"
    assert module_name.format("bookclub") in read(bookclub / "dart/lib/src/internal/app_bookclub_module.dart")
    assert module_name.format("shelf") in read(shelf / "dart/lib/src/internal/app_shelf_module.dart")


# An interface that extends one of another module names itself, because that module does not know it.
def test_an_interface_that_extends_one_of_another_package_keeps_its_own_interface(tmp_path):
    module(tmp_path, "atlas", "interface Marker +cpp +dart { height(): int32; } interface Lens +cpp { zoom(): int32; }", "{}")
    source = "import atlas.{Marker, Lens}; interface Cairn : Marker +cpp +dart { const MOST: int32 = 9; static pile(): Cairn; stones(): int32; } interface Spyglass : Lens +cpp { reach(): int32; }"
    module(tmp_path, "journal", source, "{}", "dependencies: {atlas: {path: ../atlas/module.yaml}}\n")
    output = tmp_path / "bundle"

    Compiler.from_file(tmp_path / "journal/module.yaml").generate("dart", output)

    cairn = read(output / "dart/lib/src/cairn.dart")
    assert "abstract mixin class Cairn implements Marker, ForeignInterface {\n    static const int most = 9;\n\n    /// The same object as Cairn, or null when it is not one.\n    static Cairn? cast(Marker value) => const CairnCodec().cast(value);\n\n    static Cairn pile()" in cairn
    assert "InterfaceCodec<Cairn> get interfaceCodec => const CairnCodec();" in cairn
    assert "class CairnProxy extends MarkerProxy with Cairn {" in cairn
    spyglass = read(output / "dart/lib/src/spyglass.dart")
    assert "abstract interface class Spyglass implements Lens {" in spyglass and "static Spyglass? cast(Lens value)" in spyglass and "interfaceCodec" not in spyglass


def test_dart_implements_an_interface_only_with_every_base(tmp_path):
    module(tmp_path, "shop", "interface Lamp +cpp { glow(): int32; } interface Torch : Lamp +dart { beam(): int32; }", "{}")

    with pytest.raises(SemanticError, match="Dart can implement Torch only when it can also implement every interface it inherits"):
        Compiler.from_file(tmp_path / "shop/module.yaml").generate("dart", tmp_path / "bundle")


def test_a_chain_of_dart_modules_uses_the_support_package_of_its_configuration(tmp_path):
    module(tmp_path, "shelf", SHELF, "{package: app_shelf}")
    module(tmp_path, "bookclub", BOOKCLUB, "{package: app_bookclub}", "dependencies: {shelf: {path: ../shelf/module.yaml}}\n")
    module(tmp_path, "branch", "import bookclub.Loan; interface Counter +cpp { count(loan: Loan): int32; }", "{output: out/dart}", "dependencies: {bookclub: {path: ../bookclub/module.yaml}}\n")
    compiler = Compiler.from_file(tmp_path / "branch/module.yaml")
    output = tmp_path / "elsewhere/branch"
    output.parent.mkdir()

    compiler.generate("dart", output)

    pubspec = read(output / "dart/pubspec.yaml")
    assert "polyglue_support:\n    path: ../../../branch/generated/support/dart\n" in pubspec
    assert "branch" in pubspec and "app_bookclub:\n    path: ../../../bookclub/generated/dart\n" in pubspec
    assert "app_shelf" not in pubspec
    assert compiler.validate("dart").module == ("branch",)


def test_every_dart_module_of_a_project_uses_one_support_package(tmp_path):
    module(tmp_path, "shop", "record Product { name: string; } interface Cart +cpp { static create(): Cart; count(): int32; }", "{package: shop}")
    module(tmp_path, "catalog", "record Details { name: string; } interface Catalog +cpp { static shared(): Catalog; find(id: int64): Details; }", "{package: catalog}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: shop}\nmodules: [shop/module.yaml, catalog/module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "polyglue.yaml")

    compiler.copy_support()

    for name in (("shop",), ("catalog",)):
        output = compiler.output_folder("dart", name)
        compiler.generate("dart", output, module=name)

        assert "polyglue_support:\n    path: ../../../generated/support/dart\n" in read(output / "dart/pubspec.yaml")

    assert "name: polyglue_support\n" in read(tmp_path / "generated/support/dart/pubspec.yaml")
    assert [path.relative_to(tmp_path).as_posix() for path in tmp_path.rglob("polyglue_support.dart")] == ["generated/support/dart/lib/polyglue_support.dart"]


def test_a_new_place_of_the_support_package_reaches_every_module(tmp_path):
    module(tmp_path, "shop", "record Entry { name: string; }", "{}")
    project = tmp_path / "polyglue.yaml"

    for support in ("libraries/first", "libraries/second"):
        project.write_text(f"project: {{name: app, support: {support}}}\nmodules: [shop/module.yaml]\n", encoding="utf-8")
        compiler = Compiler.from_file(project)
        compiler.generate("dart", compiler.output_folder("dart", ("shop",)))

        # No input of the shop module changed, but its package names the support folder of the project.
        assert f"path: ../../../{support}/dart\n" in read(tmp_path / "shop/generated/dart/pubspec.yaml")


def test_the_support_package_names_the_app_binary_and_the_support_folder(tmp_path):
    module(tmp_path, "atlas", "record Place { name: string; }", "{web: true}")
    (tmp_path / "polyglue.yaml").write_text("project: {name: journal, support: vendor}\nmodules: [atlas/module.yaml]\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "polyglue.yaml").copy_support()

    source = read(tmp_path / "vendor/dart/lib/src/polyglue_binary.dart")
    assert "const polyglueBinary = 'journal';" in source and "const polyglueSupport = 'vendor';" in source
    # Dart Web loads the binary through the JavaScript of the support.
    assert (tmp_path / "vendor/wasm/dart-web.mjs").is_file()


# Both modules name an instance after the first specialize name of the module that owns it.
def test_an_importing_package_uses_the_name_its_dependency_gives_an_instance(tmp_path):
    module(tmp_path, "kit", "record Page<T> { items: list<T>; } record Parcel { id: int32; } specialize Page<Parcel> as ParcelPage; specialize Page<Parcel> as Batch;", "{}")
    module(tmp_path, "desk", "import kit.{Page, Parcel, Batch}; interface Desk +cpp { sort(batch: Batch, page: Page<Parcel>): void; }", "{}", "dependencies: {kit: {path: ../kit/module.yaml}}\n")

    Compiler.from_file(tmp_path / "desk/module.yaml").generate("dart", tmp_path / "bundle")

    assert "void sort(ParcelPage batch, ParcelPage page);" in read(tmp_path / "bundle/dart/lib/src/desk.dart")
    assert "import 'package:kit/src/parcel_page.dart' show ParcelPage, ParcelPageCodec;" in read(tmp_path / "bundle/dart/lib/src/desk.dart")
