from pathlib import Path

import pytest
from swift_output import swift_text

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

DOMAIN = "enum Shade { Light = 1, Dark = 2 } flags Access { Read = 1, Write = 2 } enum Size { Small = 1 } record Parcel { weight: int32; } interface Bell { ring(): int32; } callback Notice(code: int32): int32; interface Shelf { put(size: Size): Parcel; }"
CATALOG = """
import domain.{Shade, Access, Bell, Notice, Shelf};
record Label { shade: Shade = Shade.Dark; access: Access = Access.Write; accents: list<Shade> = [Shade.Light, Shade.Dark]; spare: optional<Shade> = Shade.Light; }
interface Catalog { label(): Label; watch(bell: WeakRef<Bell>): int32; announce(notice: optional<Notice>): int32; }
interface Drawer : Shelf { close(): int32; }
"""
DEFAULTS = {
    "cpp": ("domain::Shade shade = domain::Shade::Dark;", "domain::Access access = domain::Access::Write;", "std::vector<domain::Shade> accents = {domain::Shade::Light, domain::Shade::Dark};"),
    "swift": ("Shade.dark", "import Domain"),
    "kotlin": ("shade: Shade = Shade.DARK", "import domain.Shade"),
    "java": ("Shade.DARK", "import domain.Shade;"),
    "python": ("from domain.shade import Shade", "= Shade.DARK", "from domain.access import Access", "= Access.WRITE"),
}


INHERITED = """
record Spot { x: int32; }
enum Color { Red = 1, Blue = 2 }
callback Note(value: Spot): int32;
interface Item { spot(): Spot; }
interface Root {
  spots(first: optional<Spot>): list<Spot>;
  totals(named: map<string, Spot>): Result<list<Spot>, Color>;
  changes(): Stream<Spot>;
  announce(note: optional<Note>, item: WeakRef<Item>): list<Note>;
}
"""
# What the derived module must name for the operations it inherits: the owner's helper where its language can reach it, or a helper of its own.
INHERITING = {
    "cpp": ("class Kid : public domain::Root {", "std::vector<domain::Spot> spots(std::optional<domain::Spot> first) override { return ProviderProxy::call<KidMethods::Spots>(std::move(first)); }", "polyglue::StreamSource<domain::Spot> changes() override"),
    "objc": ("struct polyglue::objc::Bridged<catalog::Kid> {", "std::vector<domain::Spot> spots(std::optional<domain::Spot> first) override", "std::vector<domain::objc::Note>(std::optional<domain::objc::Note>, polyglue::WeakRef<domain::Item>)"),
    "csharp": ("internal class KidProxy(Ticket ticket) : RootProxy(ticket), Kid", "reader.ReadOptional(reader.ReadSpot)", "(writer, item) => writer.Write(item)"),
    "python": ("from domain.root import Root", "class Kid(Root):", "#include <python/internal/domain/module-types.hpp>"),
    "java": ("import domain.Spot;",),
    "kotlin": ("import domain.Spot\n",),
    "wasm": ("import { Root } from", "export class Kid extends Root {}"),
}


def write(root: Path, target: str, domain: str = DOMAIN, catalog: str = CATALOG) -> Path:
    for name, source, extra in (("domain", domain, ""), ("catalog", catalog, "dependencies:\n  domain: {path: ../domain/module.yaml}\n")):
        folder = root / name
        folder.mkdir()
        (folder / f"{name}.idl").write_text(source, encoding="utf-8")
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{extra}targets: {{{target}: {{}}}}\n", encoding="utf-8")

    return root / "catalog/module.yaml"


# Adds the module base, with one generic record, below the domain and the catalog.
def write_base(root: Path, target: str) -> None:
    (root / "base").mkdir()
    (root / "base/base.idl").write_text("record Page<T> { items: T; }", encoding="utf-8")
    (root / "base/module.yaml").write_text(f"module: {{name: base}}\nsources: [base.idl]\ntargets: {{{target}: {{}}}}\n", encoding="utf-8")

    for name in ("domain", "catalog"):
        config = root / name / "module.yaml"
        text = config.read_text(encoding="utf-8")
        dependency = "  base: {path: ../base/module.yaml}\n"
        config.write_text(text.replace("dependencies:\n", f"dependencies:\n{dependency}") if "dependencies:" in text else f"{text}dependencies:\n{dependency}", encoding="utf-8")


@pytest.mark.parametrize("target", DEFAULTS)
def test_a_default_of_an_imported_enum_names_the_module_that_owns_it(tmp_path, target):
    output = tmp_path / "out"
    Compiler.from_file(write(tmp_path, target)).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.suffix in (".hpp", ".cpp", ".swift", ".kt", ".java", ".py"))

    assert all(expected in generated for expected in DEFAULTS[target])


@pytest.mark.parametrize("target", INHERITING)
def test_a_derived_interface_reaches_the_containers_and_streams_of_the_operations_it_inherits(tmp_path, target):
    output = tmp_path / "out"
    Compiler.from_file(write(tmp_path, target, INHERITED, "import domain.{Root}; interface Kid : Root { ping(): int32; }")).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.is_file())

    assert all(expected in generated for expected in INHERITING[target])


def test_a_type_reached_only_through_a_member_is_imported(tmp_path):
    plan = Compiler.from_file(write(tmp_path, "cpp")).validate("cpp")
    names = {used.identity for imported in plan.imports for used in imported.types}

    assert {("domain", "Bell"), ("domain", "Notice"), ("domain", "Shelf")} <= names


# A static operation can be the only one that names a type of another module.
def test_a_static_operation_imports_the_types_it_names(tmp_path):
    config = write(tmp_path, "cpp", catalog="import domain.Parcel; interface Depot +cpp { static open(): Parcel; }")
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", tmp_path / "out")

    assert [used.identity for imported in compiler.validate("cpp").imports for used in imported.types] == [("domain", "Parcel")]
    assert "static domain::Parcel open();" in (tmp_path / "out/cpp/catalog/Depot.hpp").read_text(encoding="utf-8")


@pytest.mark.parametrize("source", ["record Report { errno: int32; }", "interface Report { read(stdin: int32): int32; }", "record Report { typeof: int32; }", "record Report { linux: bool; }"])
def test_a_name_that_c_reserves_or_defines_as_a_macro_is_rejected(tmp_path, source):
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [shop.idl]\ntargets:\n  cpp: {}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Name cannot be emitted as a native identifier: (errno|stdin|typeof|linux)"):
        Compiler.from_file(tmp_path / "module.yaml").validate("cpp")


@pytest.mark.parametrize("target", ["cpp", "java", "csharp"])
def test_a_variant_case_cannot_take_the_name_of_its_variant(tmp_path, target):
    (tmp_path / "shop.idl").write_text("variant Shape { Shape: string; Empty; }", encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets:\n  cpp: {{}}\n  {target}: {{}}\n".replace("  cpp: {}\n  cpp: {}\n", "  cpp: {}\n"), encoding="utf-8")

    with pytest.raises(SemanticError, match="Native identifier collision: Shape"):
        Compiler.from_file(tmp_path / "module.yaml").validate(target)


# The catalog uses an instance the domain owns, of a generic record a third module defines.
def test_cpp_names_an_instance_in_the_namespace_of_the_module_that_defines_its_generic_record(tmp_path):
    config = write(tmp_path, "cpp", "import base.Page; interface Shelf { page(): Page<int32>; }", "import base.Page; interface Reader { read(): Page<int32>; }")
    write_base(tmp_path, "cpp")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    header = (tmp_path / "out/cpp/catalog/Reader.hpp").read_text(encoding="utf-8")

    assert "virtual base::Page<std::int32_t> read() = 0;" in header and "#include <base/Page.hpp>" in header and "domain" not in header


def test_javascript_imports_nothing_from_a_module_that_only_gives_a_generic_record(tmp_path):
    config = write(tmp_path, "wasm", "import base.Page; interface Shelf { page(): Page<int32>; }", "import domain.Shelf; interface Reader { shelf(): Shelf; }")
    write_base(tmp_path, "wasm")
    Compiler.from_file(config.parent.parent / "domain/module.yaml").generate("wasm", tmp_path / "out")

    assert all('/base.mjs"' not in (tmp_path / "out/js" / name).read_text(encoding="utf-8") for name in ("domain.mjs", "domain.d.mts"))


def test_swift_names_an_imported_instance_through_its_module(tmp_path):
    config = write(tmp_path, "swift", "record Page<T> { items: T; } specialize Page<int32> as IntPage;", "import domain.Page; record IntPage { note: string; } interface Reader { read(): Page<int32>; own(): IntPage; }")
    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = swift_text(tmp_path / "out")

    assert "func read() throws -> Domain.IntPage" in source and "func own() throws -> IntPage" in source and "Bridge.call(Domain.IntPageBridge.self)" in source


# A module owns the instance it specializes, also when the generic record comes from another module.
def test_a_specialize_name_of_an_imported_generic_record_names_the_instance(tmp_path):
    config = write(tmp_path, "swift", "record Page<T> { items: T; }", "import domain.Page; specialize Page<int32> as IntPage; interface Reader { read(): IntPage; }")
    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = swift_text(tmp_path / "out")

    assert "public struct IntPage" in source and "func read() throws -> IntPage" in source and "PageInt32" not in source
