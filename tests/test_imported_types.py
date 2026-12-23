from pathlib import Path

import pytest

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
    "cpp": ("static_cast<::domain::Shade>(2)", "::domain::Access::fromBits(UINT32_C(2))"),
    "swift": ("Domain.Shade.dark", "Domain.Access"),
    "kotlin": ("`domain`.Shade.`DARK`", "`domain`.Access.`WRITE`"),
    "java": ("domain.Shade.DARK", "domain.Access"),
    "python": ("polyglue_import_domain.Shade.DARK", "polyglue_import_domain.Access.WRITE"),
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
    "cpp": ("::domain::detail::Conversion<domain_list_spot>", "::polyglue::StreamSource<::domain::Spot, ::domain::detail::StreamDomainSpotCodec>"),
    "objc": ("DomainSpotListColorResult *",),
    "csharp": ("internal static void WriteDomainListSpot(", "global::Domain.PolyGlueNative.StreamOfferDomainStreamSpot("),
    "python": ("def polyglue_write_domain_list_spot(", "polyglue_import_domain.polyglue_offer_domain_stream_spot", "def polyglue_retained(", "import stream_producer as polyglue_stream_producer"),
    "java": ("static int offer0(long[] producer, domain.Spot item)",),
    "kotlin": ("internal fun offer0(producer: kotlin.LongArray, item: `domain`.Spot)",),
    "wasm": ("function polyglueProduceDomainStreamSpot(", "const polyglueLendNote = Note[polyglueCodecKey].lend;", "const polyglueProxyItem = Item[polyglueCodecKey].proxy;", " decodeOptional,", " requireResult,", " requireEntries,"),
}


def write(root: Path, target: str, domain: str = DOMAIN, catalog: str = CATALOG) -> Path:
    settings = "{}" if target in ("swift", "python", "csharp") else "{include_prefix: NAME}"

    for name, source, extra in (("domain", domain, ""), ("catalog", catalog, "dependencies:\n  domain: {path: ../domain/module.yaml}\n")):
        folder = root / name
        folder.mkdir()
        targets = {target: settings.replace("NAME", name)} | ({"cpp": f"{{include_prefix: {name}}}"} if target in ("python", "csharp") else {})
        (folder / f"{name}.idl").write_text(source, encoding="utf-8")
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{extra}targets:\n" + "".join(f"  {key}: {value}\n" for key, value in targets.items()), encoding="utf-8")

    return root / "catalog/module.yaml"


@pytest.mark.parametrize("target", DEFAULTS)
def test_a_default_of_an_imported_enum_names_the_module_that_owns_it(tmp_path, target):
    output = tmp_path / "out"
    Compiler.from_file(write(tmp_path, target)).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.suffix in (".hpp", ".swift", ".kt", ".java", ".py") and "support" not in path.relative_to(output).parts)

    assert all(expected in generated for expected in DEFAULTS[target])


@pytest.mark.parametrize("target", INHERITING)
def test_a_derived_interface_reaches_the_containers_and_streams_of_the_operations_it_inherits(tmp_path, target):
    output = tmp_path / "out"
    Compiler.from_file(write(tmp_path, target, INHERITED, "import domain.{Root}; interface Kid : Root { ping(): int32; }")).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.is_file() and "support" not in path.relative_to(output).parts)

    assert all(expected in generated for expected in INHERITING[target])


def test_a_javascript_module_publishes_the_codec_of_a_callback_that_typescript_declares_as_a_type(tmp_path):
    output = tmp_path / "out"
    write(tmp_path, "wasm")
    Compiler.from_file(tmp_path / "domain/module.yaml").generate("wasm", output)

    assert "export const Notice = globalThis.Object.freeze({ [polyglueCodecKey]: globalThis.Object.freeze({ contract: polyglueContract, adopt: polyglueAdoptNotice, hold: polyglueHoldNotice, lend: polyglueLendNotice, receive: polyglueReceiveNotice, transfer: polyglueTransferNotice }) });" in (
        output / "domain.mjs"
    ).read_text(encoding="utf-8")
    assert "export type Notice = (code: number) => number;" in (output / "domain.d.mts").read_text(encoding="utf-8")


def test_a_type_reached_only_through_a_member_is_imported(tmp_path):
    plan = Compiler.from_file(write(tmp_path, "cpp")).validate("cpp")
    names = {used.identity for imported in plan.imports for used in imported.types}

    assert {("domain", "Bell"), ("domain", "Notice"), ("domain", "Shelf")} <= names


@pytest.mark.parametrize("source", ["record Report { errno: int32; }", "interface Report { read(stdin: int32): int32; }"])
def test_a_name_that_the_c_library_defines_as_a_macro_is_rejected(tmp_path, source):
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [shop.idl]\ntargets:\n  cpp: {}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Name cannot be emitted as a native identifier: (errno|stdin)"):
        Compiler.from_file(tmp_path / "module.yaml").validate("cpp")


@pytest.mark.parametrize("target", ["cpp", "java", "csharp"])
def test_a_variant_case_cannot_take_the_name_of_its_variant(tmp_path, target):
    (tmp_path / "shop.idl").write_text("variant Shape { Shape: string; Empty; }", encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets:\n  cpp: {{}}\n  {target}: {{}}\n".replace("  cpp: {}\n  cpp: {}\n", "  cpp: {}\n"), encoding="utf-8")

    with pytest.raises(SemanticError, match="Native identifier collision: Shape"):
        Compiler.from_file(tmp_path / "module.yaml").validate(target)
