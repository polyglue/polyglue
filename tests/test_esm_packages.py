import json
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHOP = "record Product { name: string; } interface Cart +cpp { static create(): Cart; add(product: Product): int32; }"


def module(root: Path, name: str, source: str, targets: str, dependencies: tuple[str, ...] = (), header: str = "") -> Path:
    (root / name).mkdir(parents=True)
    (root / name / f"{name}.idl").write_text(source, encoding="utf-8")
    needed = "".join(f"  {dependency}: {{path: ../{dependency}/module.yaml}}\n" for dependency in dependencies)
    section = f"dependencies:\n{needed}" if needed else ""
    config = root / name / "module.yaml"
    config.write_text(f"module: {{name: {name}{header}}}\nsources: [{name}.idl]\n{section}targets: {targets}\n", encoding="utf-8")
    return config


def generate(config: Path) -> tuple[str, ...]:
    compiler = Compiler.from_file(config)
    targets = compiler.declared_targets()

    for target in targets:
        compiler.validate(target)
        compiler.generate(target, compiler.prepare_output(target))

    return targets


def files(folder: Path) -> set[str]:
    return set(json.loads((folder / "polyglue-manifest.json").read_text(encoding="utf-8"))["files"])


def package(folder: Path) -> dict:
    return json.loads((folder / "package.json").read_text(encoding="utf-8"))


def test_one_package_holds_the_javascript_and_its_declarations(tmp_path):
    config = module(tmp_path, "book_shop", SHOP, "{wasm: {}, javascript: {}, typescript: {}}", header=", version: 1.2.3, binary: shop_app")

    # The package has the declarations, so TypeScript writes no bundle of its own.
    assert generate(config) == ("wasm", "javascript")

    generated = tmp_path / "book_shop/generated"
    assert package(generated / "javascript") == {"name": "book-shop", "version": "1.2.3", "type": "module", "exports": {".": {"types": "./book-shop.d.mts", "default": "./book-shop.mjs"}, "./package.json": "./package.json"}}
    packaged = files(generated / "javascript")
    native = files(generated / "wasm")
    assert {"package.json", "book-shop.mjs", "book-shop.d.mts", "support/wasm/polyglue.mjs", "support/wasm/polyglue-binary.mjs"} <= packaged
    assert all(name.endswith((".mjs", ".d.mts", ".json")) for name in packaged)

    # Each file has one owner, so the WebAssembly bundle keeps only what the native build compiles.
    assert {"book-shop-wasm.cpp", "book-shop.h", "support/wasm/wasm-target.cmake", "polyglue-integration.cmake"} <= native
    assert not any(name.endswith((".mjs", ".d.mts")) for name in native)
    assert "shop_app" in (generated / "javascript/support/wasm/polyglue-binary.mjs").read_text(encoding="utf-8")


def test_a_javascript_package_has_no_declarations(tmp_path):
    generate(module(tmp_path, "shop", SHOP, '{wasm: {}, javascript: {module: "@app/shop"}}'))

    output = tmp_path / "shop/generated/javascript"
    assert package(output) == {"name": "@app/shop", "type": "module", "exports": {".": {"default": "./shop.mjs"}, "./package.json": "./package.json"}}
    assert "shop.d.mts" not in files(output)


def test_a_typescript_package_ships_javascript(tmp_path):
    generate(module(tmp_path, "shop", SHOP, "{wasm: {}, typescript: {}}"))

    output = tmp_path / "shop/generated/typescript"
    assert package(output)["exports"]["."] == {"types": "./shop.d.mts", "default": "./shop.mjs"}
    assert {"shop.mjs", "shop.d.mts", "support/wasm/polyglue.mjs"} <= files(output)


def test_a_package_imports_the_packages_of_its_dependencies(tmp_path):
    both = '{wasm: {include_prefix: app/%s}, javascript: {module: "@app/%s"}, typescript: {implementation_source: typescript, module: "@app/%s-types"}}'
    module(tmp_path, "base", "record Money { cents: int32; }", both % ("base", "base", "base"), header=", version: 2.0.0")
    module(tmp_path, "tax", "record Rate { percent: int32; }", '{wasm: {include_prefix: app/tax, module: "@app/tax/rates"}}')
    module(tmp_path, "units", "record Weight { grams: int32; }", "{wasm: {include_prefix: app/units, module: ../units/units.mjs}}")
    source = "import base.Money; import tax.Rate; import units.Weight; record Item { price: Money; rate: Rate; weight: Weight; }"
    generate(module(tmp_path, "shop", source, both % ("shop", "shop", "shop"), ("base", "tax", "units")))

    generated = tmp_path / "shop/generated"
    script = (generated / "javascript/shop.mjs").read_text(encoding="utf-8")
    declarations = (generated / "typescript/shop.d.mts").read_text(encoding="utf-8")
    assert 'from "@app/base";' in script and 'from "@app/tax/rates";' in script and 'from "../units/units.mjs";' in script
    assert 'from "@app/base-types";' in declarations

    # A relative import names no package, and a version of a dependency is the one it was generated from.
    assert package(generated / "javascript")["peerDependencies"] == {"@app/base": "2.0.0", "@app/tax": "*"}
    assert package(generated / "typescript")["peerDependencies"] == {"@app/base-types": "2.0.0", "@app/tax": "*"}


@pytest.mark.parametrize(
    ("targets", "message"),
    [
        ("{javascript: {}}", "targets.javascript needs targets.wasm"),
        ("{typescript: {}}", "targets.typescript needs targets.wasm"),
        ("{wasm: {module: shop}, javascript: {}}", "name it in targets.javascript.module"),
        ("{wasm: {}, javascript: {module: Shop}}", "Invalid targets.javascript.module: Shop"),
        ("{wasm: {}, typescript: {implementation_source: javascript}}", "declares no javascript target"),
        ("{wasm: {}, javascript: {}, typescript: {implementation_source: typescript, module: shop}}", "need different names"),
        ("{wasm: {}, javascript: {}, typescript: {module: types}}", "so set module in targets.javascript"),
    ],
)
def test_package_settings_that_contradict_each_other_are_rejected(tmp_path, targets, message):
    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(module(tmp_path, "shop", SHOP, targets)).validate("wasm")

    assert raised.value.code == "CONFIG_VALUE"


@pytest.mark.parametrize(("targets", "target", "message"), [("{wasm: {}}", "javascript", "Declare targets.javascript and targets.wasm"), ("{wasm: {}, javascript: {}, typescript: {}}", "typescript", "Choose --target javascript")])
def test_a_package_that_no_target_owns_is_rejected(tmp_path, targets, target, message):
    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(module(tmp_path, "shop", SHOP, targets)).validate(target)

    assert raised.value.code == "TARGET_UNSUPPORTED"
