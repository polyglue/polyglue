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
LOCAL = re.compile(r"""^\s*(?:#\s*(?:include|import)|import|export|part(?: of)?|header)\s+["']([^"':]+)["']|\bif \(dart\.library\.js_interop\) '([^':]+)'""", re.MULTILINE)


def write_module(root: Path, name: str, source: str, naming: str, extra: str = "") -> Path:
    settings = {"dart": "{web: true}", "objc": f"{{prefix: {name.capitalize()}}}"}
    targets = "\n".join(f"  {target}: {settings.get(target, '{}')}" for target in TARGETS)
    root.mkdir(parents=True)
    (root / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n{naming}\n{extra}targets:\n{targets}\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


# The files of one target in the folder that all targets of a module share.
def generated(root: Path, module: str, target: str) -> list[Path]:
    folder = root / module / "generated"
    manifest = json.loads((folder / "polyglue-manifest.json").read_text(encoding="utf-8"))
    return [folder / name for name in manifest["bundles"][module][target]["files"]]


@pytest.fixture(scope="module", params=["{case: PascalCase, prefix: Gen, suffix: File}", "snake_case"])
def bundles(request, tmp_path_factory):
    root = tmp_path_factory.mktemp("names")
    naming = f"naming: {{files: {request.param}}}"
    write_module(root / "stock", "stock", STOCK, naming)
    write_module(root / "shop", "shop", SHOP, naming, "dependencies: {stock: {path: ../stock/module.yaml}}\n")

    for module in ("stock", "shop"):
        compiler = Compiler.from_file(root / module / "module.yaml")
        compiler.copy_support()

        for target in TARGETS:
            compiler.generate(target, compiler.output_folder(target, (module,)))

    return request.param, root


# Every file that C or C++ includes exists under the name the setting gives it.
@pytest.mark.parametrize(
    ("rule", "expected"),
    [
        ("{case: PascalCase, prefix: Gen, suffix: File}", {"cpp/shop/GenOrderLineFile.hpp", "c/shop/GenOrderLineFile.h", "bridge/common/shop/GenOrderViewFile.cpp", "c/internal/shop/GenOrderChangedFile.cpp", "cpp/shop/GenConstantsFile.hpp", "c/shop/GenConstantsFile.h"}),
        ("snake_case", {"cpp/shop/order_line.hpp", "c/shop/order_line.h", "bridge/common/shop/order_view.cpp", "c/internal/shop/order_changed.cpp", "cpp/shop/constants.hpp"}),
        ("{suffix: _gen}", {"cpp/shop/OrderLine_gen.hpp", "c/shop/order-line_gen.h", "bridge/common/shop/OrderView_gen.cpp", "c/internal/shop/order-changed_gen.cpp"}),
    ],
)
def test_every_include_of_c_and_cpp_names_an_existing_file(tmp_path, rule, expected):
    naming = f"naming: {{files: {rule}}}"
    write_module(tmp_path / "stock", "stock", STOCK, naming)
    write_module(tmp_path / "shop", "shop", SHOP, naming, "dependencies: {stock: {path: ../stock/module.yaml}}\n")
    files: dict[str, str] = {}

    for module in ("stock", "shop"):
        names = Compiler.from_file(tmp_path / module / "module.yaml").generate("c", tmp_path / f"{module}-out")
        files |= {name: (tmp_path / f"{module}-out" / name).read_text(encoding="utf-8") for name in names}

    # The include path of an app has the folder of the generated code and its folders of C and C++.
    reachable = {name.removeprefix(root) for name in files for root in ("", "c/", "cpp/") if name.startswith(root)}
    included = {include for text in files.values() for include in re.findall(r"^#include <((?!polyglue/)[^>]+/[^>]+)>$", text, re.MULTILINE)}

    assert expected <= files.keys()
    assert len(included) > 20 and included - reachable == set()


@pytest.mark.parametrize("target", [target for target in TARGETS if target not in ("c", "cpp")])
def test_every_reference_between_generated_files_names_an_existing_file(bundles, target):
    _, root = bundles
    # The names keep their case, because a file system that ignores case would hide a wrong reference.
    names = {path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file()}
    checked = 0

    for path in generated(root, "shop", target):
        text = path.read_text(encoding="utf-8")
        references = [match[1] or match[2] for match in LOCAL.finditer(text)]

        for reference in (*references, *re.findall(r'^import .* from "(\.[^"]+)";$', text, re.MULTILINE)):
            parts = (path.parent / reference).relative_to(root).as_posix().split("/")
            resolved: list[str] = []

            for part in parts:
                if part == "..":
                    resolved.pop()
                else:
                    resolved.append(part)

            # The headers of an Objective-C module are on the include path of its bridge and of the modules that import it.
            candidates = {"/".join(resolved), f"shop/generated/objc/{reference}", f"stock/generated/objc/{reference}"}
            assert candidates & names, (path, reference)
            checked += 1

        for reference in re.findall(r"package:stock/(src/[^']+)'", text):
            assert f"stock/generated/dart/lib/{reference}" in names, (path, reference)
            checked += 1

        # The C++ bridge of a language includes the other files from the folder of the generated code.
        for reference in re.findall(r"^#include <((?:bridge|jni|objc)/[^>]+)>$", text, re.MULTILINE):
            assert {f"shop/generated/{reference}", f"stock/generated/{reference}"} & names, (path, reference)
            checked += 1

    # Swift finds everything through modules.
    assert checked or target == "swift"


def test_the_files_follow_the_setting_where_the_toolchain_leaves_the_name_free(bundles):
    rule, root = bundles
    shop = root / "shop/generated"
    affixed = rule != "snake_case"
    module, declaration = ("GenShopFile", "GenOrderLineFile") if affixed else ("shop", "order_line")
    names = {path.relative_to(shop).as_posix() for path in shop.rglob("*")}

    assert {f"swift/{declaration}.swift", f"js/{module}.mjs", f"js/{module}.d.mts", f"csharp/{declaration}.cs"} <= names
    assert {f"dart/lib/src/{declaration}.dart", "dart/lib/shop.dart", "objc/module.modulemap", "c/module.modulemap"} <= names
    # Java and Python fix the names of their own files, and their native sources still follow the module.
    assert {"java/shop/OrderLine.java", "python/shop/order_line.py", f"bridge/jni/kotlin/shop/{'GenOrderViewFile' if affixed else 'order_view'}.cpp"} <= names


def test_a_target_changes_one_property_of_its_own_files_only(tmp_path):
    config = tmp_path / "module/module.yaml"
    write_module(tmp_path / "module", "shop", "record OrderLine { id: int32; } interface Till +cpp { static create(): Till; total(): int32; }", "naming: {files: {case: snake_case, suffix: _gen}}")
    config.write_text("module: {name: shop}\nsources: [main.idl]\nnaming: {files: {case: snake_case, suffix: _gen}}\ntargets:\n  c: {naming: {files: {suffix: _c}}}\n  cpp: {naming: {files: PascalCase}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("c", tmp_path / "out")

    assert {path.name for path in (tmp_path / "out/c/shop").iterdir()} == {"order_line_c.h", "till_c.h"}
    assert {path.name for path in (tmp_path / "out/cpp/shop").iterdir()} == {"OrderLine_gen.hpp", "Till_gen.hpp"}
    assert "#include <shop/till_c.h>\n" in (tmp_path / "out/c/internal/shop/till_c.cpp").read_text(encoding="utf-8")
    assert "#include <bridge/common/shop/Till_gen.hpp>\n" in (tmp_path / "out/bridge/common/shop/Till_gen.cpp").read_text(encoding="utf-8")


def test_a_managed_target_changes_one_property_of_its_own_files_only(tmp_path):
    config = tmp_path / "module/module.yaml"
    write_module(tmp_path / "module", "shop", "record OrderLine { id: int32; } interface Till +cpp { static create(): Till; total(): int32; }", "naming: {files: {case: snake_case, suffix: _gen}}")
    config.write_text("module: {name: shop}\nsources: [main.idl]\nnaming: {files: {case: snake_case, suffix: _gen}}\ntargets:\n  kotlin: {naming: {files: {suffix: ''}}}\n  wasm: {}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)

    for target in ("kotlin", "wasm"):
        compiler.generate(target, tmp_path / target)

    assert (tmp_path / "kotlin/kotlin/shop/order_line.kt").is_file() and (tmp_path / "kotlin/cpp/shop/order_line_gen.hpp").is_file()
    assert {path.name for path in tmp_path.glob("wasm/js/*.mjs")} == {"shop_gen.mjs"}


@pytest.mark.parametrize(
    ("target", "source", "message"),
    [
        ("c", '@c.name("orderLine") record OrderLine { id: int32; } record Order { line: int32; } @c.name("order_line") record Other { id: int32; }', "give the same file"),
        ("kotlin", '@kotlin.name("HTTPOrder") record First { id: int32; } @kotlin.name("HttpOrder") record Second { id: int32; }', "share the name kotlin/shop/HttpOrder.kt"),
        ("csharp", '@csharp.name("HTTPOrder") record First { id: int32; } @csharp.name("HttpOrder") record Second { id: int32; }', "share the name csharp/HttpOrder.cs"),
        ("dart", '@c.name("orderLine") record OrderLine { id: int32; } @c.name("order_line") record Other { id: int32; }', "give the same file"),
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


def test_a_name_that_changes_only_its_case_replaces_the_old_file(tmp_path):
    config = tmp_path / "module.yaml"
    (tmp_path / "main.idl").write_text("record OrderLine { id: int32; } record User { id: int32; }", encoding="utf-8")
    text = "module: {name: shop}\nsources: [main.idl]\ntargets: {kotlin: {}}\n"
    config.write_text(text, encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "out")
    config.write_text(text + "naming: {files: camelCase}\n", encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "out")

    manifest = json.loads((tmp_path / "out/polyglue-manifest.json").read_text(encoding="utf-8"))
    names = {path.relative_to(tmp_path / "out").as_posix() for path in (tmp_path / "out").rglob("*.*") if path.is_file() and path.suffix in {".cpp", ".h", ".hpp", ".kt"}}
    assert {name for name in names if name.startswith(("bridge/jni/", "kotlin/"))} == {"bridge/jni/kotlin/shop/module-types.hpp", "kotlin/shop/orderLine.kt", "kotlin/shop/user.kt"}
    assert set(manifest["bundles"]["shop"]["kotlin"]["files"]) == names

    config.write_text(text + "naming: {files: PascalCase}\n", encoding="utf-8")
    Compiler.from_file(config).generate("kotlin", tmp_path / "out")
    assert {path.name for path in (tmp_path / "out/kotlin/shop").iterdir()} == {"OrderLine.kt", "User.kt"}

    (tmp_path / "out/kotlin/shop/User.kt").write_text("edited", encoding="utf-8")
    config.write_text(text + "naming: {files: camelCase}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="edited"):
        Compiler.from_file(config).generate("kotlin", tmp_path / "out")
