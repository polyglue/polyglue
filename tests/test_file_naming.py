import json
import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

STOCK = """
enum StockLevel { Low = 1, High = 2 }
record StockItem { name: string; level: StockLevel = StockLevel.Low; }
interface StockRoom +cpp { static create(): StockRoom; item(): StockItem; }
"""
SHOP = """
import stock.StockItem;
import stock.StockLevel;
import stock.StockRoom;
const MaxItems: int32 = 3;
flags OrderFlags { Paid = 1, Sent = 2 }
record OrderLine { item: StockItem; level: StockLevel; marks: OrderFlags; note: optional<string>; }
record OrderPage<T> { values: list<T>; }
specialize OrderPage<OrderLine> as OrderLines;
variant OrderState { Open; Closed: OrderLine; }
callback OrderChanged(line: OrderLine): void;
interface OrderView +cpp { static create(): OrderView; lines(): list<OrderLine>; numbers(): list<int32>; }
interface OrderDetail : OrderView +cpp { state(): OrderState; page(): OrderLines; watch(changed: OrderChanged): void; }
interface OrderSink { put(line: OrderLine): Result<bool, StockLevel>; room(): StockRoom; }
"""
TARGETS = ("c", "cpp", "swift", "objc", "java", "kotlin", "dart", "wasm", "python", "csharp")
LOCAL = re.compile(r"""^\s*(?:#\s*(?:include|import)|import|export|part(?: of)?|umbrella header|exclude header)\s+["']([^"':]+)["']|\bif \(dart\.library\.js_interop\) '([^':]+)'""", re.MULTILINE)


def write_module(root: Path, name: str, source: str, naming: str, extra: str = "") -> Path:
    prefixes = {target: f"{{include_prefix: app/{target}}}" for target in ("c", "cpp", "objc", "java", "kotlin", "dart", "wasm")} | {"dart": "{include_prefix: app/dart, web: true}", "objc": f"{{include_prefix: app/objc, prefix: {name.capitalize()}}}"}
    targets = "\n".join(f"  {target}: {prefixes.get(target, '{}')}" for target in TARGETS)
    root.mkdir(parents=True)
    (root / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n{naming}\n{extra}targets:\n{targets}\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


def generated(folder: Path) -> list[Path]:
    return [path for path in folder.rglob("*") if path.is_file() and not {"support", "dart-support"} & set(path.relative_to(folder).parts)]


@pytest.fixture(scope="module", params=["{case: PascalCase, prefix: Gen, suffix: File}", "snake_case"])
def bundles(request, tmp_path_factory):
    root = tmp_path_factory.mktemp("names")
    naming = f"naming: {{files: {request.param}}}"
    write_module(root / "stock", "stock", STOCK, naming)
    write_module(root / "shop", "shop", SHOP, naming, "dependencies: {stock: {path: ../stock/module.yaml}}\n")

    for module in ("stock", "shop"):
        compiler = Compiler.from_file(root / module / "module.yaml")

        for target in TARGETS:
            compiler.generate(target, compiler.prepare_output(target))

    return request.param, root


@pytest.mark.parametrize("target", TARGETS)
def test_every_reference_between_generated_files_names_an_existing_file(bundles, target):
    _, root = bundles
    folder = root / "shop/generated" / target
    # The names keep their case, because a file system that ignores case would hide a wrong reference.
    names = {path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file()}
    other = root / "stock/generated" / target
    checked = 0

    for path in generated(folder):
        for match in LOCAL.finditer(path.read_text(encoding="utf-8")):
            reference = match[1] or match[2]
            parts = (path.parent / reference).relative_to(root).as_posix().split("/")
            resolved: list[str] = []

            for part in parts:
                if part == "..":
                    resolved.pop()
                else:
                    resolved.append(part)

            # The umbrella and private headers of an imported Objective-C module are on the include path of the importing one.
            candidates = {"/".join(resolved), (other / "objc" / reference).relative_to(root).as_posix(), (folder / reference).relative_to(root).as_posix()}
            assert candidates & names, (path, reference)
            checked += 1

        for reference in re.findall(rf"[<\"](app/{target}/[^>\"]+)[>\"]", path.read_text(encoding="utf-8")):
            assert {f"{module}/generated/{target}/include/{reference}" for module in ("stock", "shop")} & names, (path, reference)

        for reference in re.findall(r"package:stock/(src/[^']+)'", path.read_text(encoding="utf-8")):
            assert f"stock/generated/{target}/dart/lib/{reference}" in names, (path, reference)

    assert checked or target in ("kotlin", "java", "python", "wasm", "csharp", "swift")


def test_the_c_headers_are_the_same_in_every_bundle(bundles):
    _, root = bundles
    headers = {path.name: path.read_bytes() for path in (root / "shop/generated/c/include/app/c").rglob("*.h")}
    assert len(headers) > 8

    for target in ("cpp", "objc", "java", "kotlin", "dart", "wasm"):
        copies = {path.name: path.read_bytes().replace(f"<app/{target}/".encode(), b"<app/c/") for path in (root / f"shop/generated/{target}/include/app/{target}").rglob("*.h")}
        assert copies == headers, target


def test_the_files_follow_the_setting_where_the_toolchain_leaves_the_name_free(bundles):
    rule, root = bundles
    shop = root / "shop/generated"
    affixed = rule != "snake_case"
    module, declaration, adapter, glue = ("GenShopFile", "GenOrderLineFile", "GenShopOrderSinkAdapterFile", "GenShopKotlinFile") if affixed else ("shop", "order_line", "shop_order_sink_adapter", "shop_kotlin")
    names = {path.relative_to(shop).as_posix() for path in shop.rglob("*")}

    assert {f"cpp/include/app/cpp/{module}.hpp", f"cpp/include/app/cpp/{module}/{declaration}.hpp", f"c/include/app/c/{module}/{declaration}.h"} <= names
    assert {f"swift/{module}.swift", f"wasm/{module}.mjs", f"wasm/{module}.d.mts", f"csharp/csharp/{declaration}.cs"} <= names
    assert {f"dart/dart/lib/src/{adapter}.dart", f"kotlin/{glue}.cpp", "dart/dart/lib/shop.dart", "objc/objc/module.modulemap", "swift/native-abi/ShopNativeABI.h"} <= names
    # Java and Python fix the names of their own files, and their native sources and C headers still follow the module.
    assert {"java/java/shop/OrderLine.java", "python/python/shop/bindings.py", f"python/{module}.h"} <= names
    # Dart Web loads the generated JavaScript module by its file.
    assert f"'stock': '{'GenStockFile' if affixed else 'stock'}'" in (root / "stock/generated/dart/dart-support/lib/polyglue_binary.dart").read_text(encoding="utf-8")


def test_a_target_changes_one_property_of_its_own_files_only(tmp_path):
    config = tmp_path / "module/module.yaml"
    write_module(tmp_path / "module", "shop", "record OrderLine { id: int32; }", "naming: {files: {case: snake_case, suffix: _gen}}")
    config.write_text("module: {name: shop}\nsources: [main.idl]\nnaming: {files: {case: snake_case, suffix: _gen}}\ntargets:\n  cpp: {naming: {files: PascalCase}}\n  kotlin: {naming: {files: {suffix: ''}}}\n  wasm: {}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)

    for target in ("cpp", "kotlin", "wasm"):
        compiler.generate(target, tmp_path / target)

    assert {path.name for path in (tmp_path / "cpp/shop_gen").iterdir()} == {"order_line_gen.h", "OrderLine_gen.hpp"}
    assert '#include "order_line_gen.h"' in (tmp_path / "cpp/shop_gen/OrderLine_gen.hpp").read_text(encoding="utf-8")
    assert re.findall(r'#include "(.*)"', (tmp_path / "cpp/Shop_gen.hpp").read_text(encoding="utf-8")) == ["shop_gen.h", "shop_gen/OrderLine_gen.hpp"]
    assert (tmp_path / "kotlin/kotlin/shop/order_line.kt").is_file() and (tmp_path / "kotlin/shop_gen/order_line_gen.h").is_file()
    assert {path.name for path in tmp_path.glob("wasm/*.mjs")} == {"shop_gen.mjs"}


def test_the_c_target_names_the_headers_of_every_bundle(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [main.idl]\ntargets: {c: {naming: {files: PascalCase}}, cpp: {}}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record OrderLine { id: int32; }", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("cpp", tmp_path / "out")

    assert {path.name for path in (tmp_path / "out/Shop").iterdir()} == {"OrderLine.h", "order-line.hpp"}


@pytest.mark.parametrize(
    ("target", "source", "message"),
    [
        ("c", '@c.name("orderLine") record OrderLine { id: int32; } record Order { line: int32; } @c.name("order_line") record Other { id: int32; }', "give the same header"),
        ("kotlin", '@kotlin.name("HTTPOrder") record First { id: int32; } @kotlin.name("HttpOrder") record Second { id: int32; }', "share the name kotlin/shop/HttpOrder.kt"),
        ("csharp", '@csharp.name("HTTPOrder") record First { id: int32; } @csharp.name("HttpOrder") record Second { id: int32; }', "share the name csharp/HttpOrder.cs"),
        ("dart", '@c.name("orderLine") record OrderLine { id: int32; } @c.name("order_line") record Other { id: int32; }', "give the same header"),
    ],
)
def test_two_declarations_that_get_one_file_name_fail(tmp_path, target, source, message):
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [main.idl]\nnaming: {{files: PascalCase}}\ntargets: {{{target}: {{}}}}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text(source, encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape(message)) as raised:
        Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize(
    ("targets", "code", "message"),
    [
        ("{java: {naming: {files: snake_case}}}", "CONFIG_VALUE", "targets.java.naming.files cannot be set, because Java requires every public type in a file with its own name"),
        ("{python: {naming: {files: snake_case}}}", "CONFIG_VALUE", "targets.python.naming.files cannot be set, because Python imports a module by the name of its file"),
        ("{c: {naming: {methods: snake_case}}}", "CONFIG_UNKNOWN_KEY", "Unknown or unsupported targets.c.naming keys: methods"),
        ("{cpp: {naming: {files: {case: Title}}}}", "CONFIG_VALUE", "targets.cpp.naming.files.case must be one of PascalCase, camelCase, snake_case, SCREAMING_SNAKE_CASE, kebab-case"),
        ("{cpp: {naming: {files: {suffix: ../x}}}}", "CONFIG_VALUE", "targets.cpp.naming.files.suffix must contain only ASCII letters, digits and underscores"),
        ("{cpp: {naming: {types: kebab-case}}}", "CONFIG_VALUE", "targets.cpp.naming.types.case must be one of PascalCase, camelCase, snake_case, SCREAMING_SNAKE_CASE"),
    ],
)
def test_a_target_that_cannot_honor_the_setting_rejects_it(tmp_path, targets, code, message):
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [main.idl]\ntargets: {targets}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record OrderLine { id: int32; }", encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape(message)) as raised:
        Compiler.from_file(tmp_path / "module.yaml").modules()

    assert raised.value.code == code


def test_a_configured_name_never_hides_a_standard_header(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: ti}\nsources: [main.idl]\nnaming: {files: {suffix: me}}\ntargets: {c: {}}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record OrderLine { id: int32; }", encoding="utf-8")

    with pytest.raises(SemanticError, match="writes the C header time.h, which hides the standard header"):
        Compiler.from_file(tmp_path / "module.yaml").generate("c", tmp_path / "out")


def test_a_name_that_changes_only_its_case_replaces_the_old_file(tmp_path):
    config = tmp_path / "module.yaml"
    (tmp_path / "main.idl").write_text("record OrderLine { id: int32; } record User { id: int32; }", encoding="utf-8")
    text = "module: {name: shop}\nsources: [main.idl]\ntargets: {kotlin: {}}\n"
    config.write_text(text, encoding="utf-8")
    compiler = Compiler.from_file(config)
    compiler.generate("kotlin", tmp_path / "out")
    config.write_text(text + "naming: {files: camelCase}\n", encoding="utf-8")
    compiler.generate("kotlin", tmp_path / "out")

    manifest = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))
    assert {path.name for path in (tmp_path / "out/kotlin/shop").iterdir()} == {"orderLine.kt", "user.kt"}
    assert set(manifest["retired"]) == {"shop-kotlin.cpp", "shop/order-line.h"}

    # A retired file keeps the old name of the folder that changed its case, and the output still belongs to the module.
    config.write_text(text + "naming: {files: PascalCase}\n", encoding="utf-8")
    compiler.generate("kotlin", tmp_path / "out")
    assert compiler.generate("kotlin", tmp_path / "out", cleanup_retired=True)
    assert {path.name for path in (tmp_path / "out/kotlin/shop").iterdir()} == {"OrderLine.kt", "User.kt"}

    (tmp_path / "out/kotlin/shop/User.kt").write_text("edited", encoding="utf-8")
    config.write_text(text + "naming: {files: camelCase}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Owned file was edited"):
        compiler.generate("kotlin", tmp_path / "out")
