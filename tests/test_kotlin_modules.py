from pathlib import Path

from generated_files import body

from polyglue.compiler import Compiler

PANTRY = "record Item { name: string; grams: int32; } enum Measure { Gram = 1, Piece = 2 } flags Diet { Vegan = 1 } interface Scale { weigh(item: Item): int32; }"
KITCHEN = "import pantry.{Item, Measure, Diet, Scale}; record Portion { item: Item; measure: Measure; diet: Diet; extras: list<Item>; spare: optional<Item>; } interface Kitchen +cpp { static create(): Kitchen; cook(portion: Portion): Portion; weigh(scale: Scale, item: Item): int32; scale(): Scale; }"


def linked_project(root: Path, package: str) -> Compiler:
    (root / "pantry").mkdir(parents=True)
    (root / "kitchen").mkdir()
    (root / "pantry/pantry.idl").write_text(PANTRY, encoding="utf-8")
    (root / "pantry/module.yaml").write_text(f"module: {{name: pantry}}\nsources: [pantry.idl]\ntargets:\n  kotlin: {{package: {package}, include_prefix: app/pantry}}\n", encoding="utf-8")
    (root / "kitchen/kitchen.idl").write_text(KITCHEN, encoding="utf-8")
    (root / "kitchen/module.yaml").write_text("module: {name: kitchen}\nsources: [kitchen.idl]\ndependencies: {pantry: {path: ../pantry/module.yaml}}\ntargets:\n  kotlin: {package: app.kitchen}\n", encoding="utf-8")
    return Compiler.from_file(root / "kitchen/module.yaml")


def test_kotlin_refers_to_dependency_declarations_through_their_own_package_and_codecs(tmp_path):
    linked_project(tmp_path / "first", "app.pantry").generate("kotlin", tmp_path / "first/out")
    output = tmp_path / "first/out"
    portion = (output / "kotlin/app/kitchen/Portion.kt").read_text(encoding="utf-8")
    binding = (output / "kotlin/app/kitchen/KitchenBinding.kt").read_text(encoding="utf-8")
    lists = (output / "kotlin/app/kitchen/_polyglue-record-lists.kt").read_text(encoding="utf-8")
    glue = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")

    assert "val `item`: `app`.`pantry`.Item," in portion
    assert "`app`.`pantry`.Measure.fromRawValue(words[offset + 2].toInt())" in portion
    assert "`app`.`pantry`.polyglueWriteItem(value.`item`, words, offset + 0, references, failure)" in portion
    assert "`app`.`pantry`.ScaleBinding.write(`scale`, polyglueExchange)" in binding
    assert "return `app`.`pantry`.ScaleBinding.read(polyglueResult, 0, polyglueExchange)" in binding
    assert "items.add(`app`.`pantry`.polyglueReadItem(words, 0, bytes))" in lists
    assert "static polyglue_status readPolygluePantryValueItem(" in glue
    assert body(glue).startswith('#include "polyglue-native.h"')
    assert "#include <app/pantry/pantry.h>" in header
    assert not (output / "kotlin/app/kitchen/Item.kt").exists()

    renamed = tmp_path / "renamed/out"
    linked_project(tmp_path / "renamed", "store.goods").generate("kotlin", renamed)
    assert "val `item`: `store`.`goods`.Item," in (renamed / "kotlin/app/kitchen/Portion.kt").read_text(encoding="utf-8")


def test_kotlin_bundle_publishes_its_header_under_the_include_prefix(tmp_path):
    output = tmp_path / "out"
    compiler = linked_project(tmp_path, "app.pantry")
    Compiler.from_file(tmp_path / "pantry/module.yaml").generate("kotlin", output)

    assert (output / "include/app/pantry/pantry.h").is_file()
    assert not (output / "polyglue-native.h").exists()
    assert body((output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")).startswith('#include "include/app/pantry/pantry.h"')
    assert compiler.validate("kotlin").module == ("kitchen",)
