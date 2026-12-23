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


def write(root: Path, target: str) -> Path:
    settings = "{}" if target in ("swift", "python") else "{include_prefix: NAME}"

    for name, source, extra in (("domain", DOMAIN, ""), ("catalog", CATALOG, "dependencies:\n  domain: {path: ../domain/module.yaml}\n")):
        folder = root / name
        folder.mkdir()
        targets = {target: settings.replace("NAME", name)} | ({"cpp": f"{{include_prefix: {name}}}"} if target == "python" else {})
        (folder / f"{name}.idl").write_text(source, encoding="utf-8")
        (folder / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{extra}targets:\n" + "".join(f"  {key}: {value}\n" for key, value in targets.items()), encoding="utf-8")

    return root / "catalog/module.yaml"


@pytest.mark.parametrize("target", DEFAULTS)
def test_a_default_of_an_imported_enum_names_the_module_that_owns_it(tmp_path, target):
    output = tmp_path / "out"
    Compiler.from_file(write(tmp_path, target)).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.suffix in (".hpp", ".swift", ".kt", ".java", ".py") and "support" not in path.relative_to(output).parts)

    assert all(expected in generated for expected in DEFAULTS[target])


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
