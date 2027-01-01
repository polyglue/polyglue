import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHOP = """
enum Size { Small = 1 }
const Limit: int32 = 3;
const Fallback: optional<Size> = Size.Small;
record Page<T> { items: list<T>; }
specialize Page<Item> as ItemPage;
record Item { name: string; size: Size; }
callback Changed(item: Item): void;
interface Cart +cpp { static create(): Cart; add(item: Item): void; owner(): Customer; watch(changed: Changed): void; page(): ItemPage; }
interface Customer +cpp { carts(): list<Cart>; }
"""


def module(root: Path, source: str, name: str = "shop", targets: str = "  c: {}\n  cpp: {}\n") -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\ntargets:\n{targets}", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


# The headers of generated modules that a file includes.
def included(path: Path) -> list[str]:
    return re.findall(r"^#include <((?!polyglue/)[^>]+/[^>]+)>$", path.read_text(encoding="utf-8"), flags=re.MULTILINE)


def test_every_declaration_has_a_header_that_includes_what_it_needs(tmp_path):
    Compiler.from_file(module(tmp_path / "module", SHOP)).generate("c", tmp_path / "out")
    folder = tmp_path / "out/cpp/shop"
    native = tmp_path / "out/c/shop"

    assert {path.name for path in folder.iterdir()} == {"Cart.hpp", "Changed.hpp", "Constants.hpp", "Customer.hpp", "Item.hpp", "ItemPage.hpp", "Page.hpp", "Size.hpp"}
    assert {path.name for path in native.iterdir()} == {"cart.h", "changed.h", "constants.h", "customer.h", "item.h", "item-page.h", "page-item.h", "size.h"}
    assert included(native / "size.h") == [] and included(folder / "Size.hpp") == []
    assert included(folder / "Item.hpp") == ["shop/Size.hpp"] and included(native / "item.h") == ["shop/size.h"]
    assert included(folder / "Constants.hpp") == ["shop/Size.hpp"] and included(folder / "Changed.hpp") == ["shop/Item.hpp"]
    # A template names no argument, and the header of its alias completes both.
    assert included(folder / "Page.hpp") == [] and included(folder / "ItemPage.hpp") == ["shop/Item.hpp", "shop/Page.hpp"]

    # Interfaces that name each other need only a forward declaration in C++ and a reference in C.
    assert "\nclass Customer;\n" in (folder / "Cart.hpp").read_text(encoding="utf-8") and "shop/Customer.hpp" not in included(folder / "Cart.hpp")
    assert "typedef polyglue_token shop_customer_ref;" in (native / "cart.h").read_text(encoding="utf-8") and included(native / "customer.h") == []


def test_generation_is_deterministic(tmp_path):
    compiler = Compiler.from_file(module(tmp_path / "module", SHOP))
    compiler.generate("c", tmp_path / "out")
    compiler.generate("c", tmp_path / "again")
    files = [path.relative_to(tmp_path / "out") for path in (tmp_path / "out").rglob("*") if path.is_file()]

    assert len(files) > 10 and all((tmp_path / "out" / name).read_bytes() == (tmp_path / "again" / name).read_bytes() for name in files)


def test_a_header_includes_another_module_only_when_it_names_it(tmp_path):
    module(tmp_path / "base", "record User { id: uint64; } record Box<T> { value: T; } interface Named { name(): string; }", "base", "  cpp: {}\n")
    source = "import base as base;\nrecord Order { user: base.User; }\nrecord Plain { id: int32; }\ninterface Boxes { box(): base.Box<int32>; }\ninterface Member : base.Named { age(): int32; }\n"
    config = module(tmp_path / "order", source, "order")
    config.write_text(config.read_text(encoding="utf-8") + "dependencies: {base: {path: ../base/module.yaml}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")
    folder = tmp_path / "out/cpp/order"

    assert included(folder / "Order.hpp") == ["base/User.hpp"] and included(folder / "Member.hpp") == ["base/Named.hpp"] and included(folder / "Boxes.hpp") == ["base/Box.hpp"]
    assert included(folder / "Plain.hpp") == []


@pytest.mark.parametrize(
    ("source", "message"),
    [("record Constants { id: int32; } const Limit: int32 = 3;", "shop_constants and Constants give the same file shop/Constants. Rename one declaration or set @cpp.name"), ('record FooBar { id: int32; } @c.name("other") record Foobar { id: int32; }', "shop_foo_bar and shop_other give the same file shop/Foobar")],
)
def test_declarations_that_would_share_a_file_are_rejected(tmp_path, source, message):
    with pytest.raises(SemanticError, match=re.escape(message)) as raised:
        Compiler.from_file(module(tmp_path / "module", source)).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME"
    assert not (tmp_path / "out").exists()


def test_a_module_folder_never_mixes_with_the_system_headers(tmp_path):
    source = "record Types { id: int32; }"

    with pytest.raises(SemanticError, match="Module sys writes its headers to the folder sys"):
        Compiler.from_file(module(tmp_path / "plain", source, "sys")).generate("c", tmp_path / "out")


def test_a_stored_callback_can_name_a_callback_of_another_header(tmp_path):
    source = "callback Inner(value: int32): int32; callback Outer(inner: Inner): void; record Job { outer: Outer; } interface Runner { run(job: Job): void; }"
    Compiler.from_file(module(tmp_path / "module", source)).generate("cpp", tmp_path / "out")

    assert included(tmp_path / "out/cpp/shop/Outer.hpp") == ["shop/Inner.hpp"]
    assert included(tmp_path / "out/cpp/shop/Job.hpp") == ["shop/Outer.hpp"]


# Of two declarations that need each other, one header declares its own first and includes the other one after it.
@pytest.mark.parametrize(
    ("source", "first", "second"),
    [
        ("callback Finished(job: Job): int32; record Job { finished: optional<Finished>; stopped: optional<Finished>; }", ("cpp/shop/Finished.hpp", "using Finished ="), ("cpp/shop/Job.hpp", "struct Job {")),
        ("record Tree { rows: list<Branch>; } record Branch { tree: Tree; }", ("cpp/shop/Tree.hpp", "struct Tree {"), ("cpp/shop/Branch.hpp", "struct Branch {")),
        ("variant Tree { Leaf; Pair: Branch; } record Branch { trees: list<Tree>; }", ("cpp/shop/Branch.hpp", "struct Branch {"), ("cpp/shop/Tree.hpp", "struct Tree {")),
        ("record Tree<T> { rows: list<Branch<T>>; } record Branch<T> { tree: Tree<T>; leaf: T; }", ("cpp/shop/Tree.hpp", "struct Tree {"), ("cpp/shop/Branch.hpp", "struct Branch {")),
        ("record Tree { rows: list<Branch>; } record Branch { tree: Tree; }", ("c/shop/tree.h", "typedef struct shop_tree {"), ("c/shop/branch.h", "typedef struct shop_branch {")),
    ],
)
def test_declarations_that_need_each_other_have_an_order(tmp_path, source, first, second):
    Compiler.from_file(module(tmp_path / "module", source)).generate("c", tmp_path / "out")

    for (path, declaration), (other, _), later in ((first, second, True), (second, first, False)):
        text = (tmp_path / "out" / path).read_text(encoding="utf-8")
        include = f"#include <{other.split('/', 1)[1]}>"

        assert text.count(include) == 1 and (text.index(include) > text.index(declaration)) is later


# The conversions of a module share one file, where a record comes after the ones it holds.
def test_a_conversion_comes_after_the_ones_it_needs(tmp_path):
    source = "record Tree { rows: list<Branch>; } record Branch { tree: Tree; leaf: Leaf; } record Leaf { name: string; }"
    Compiler.from_file(module(tmp_path / "module", source)).generate("c", tmp_path / "out")
    text = (tmp_path / "out/c/internal/shop/module-types.hpp").read_text(encoding="utf-8")

    assert [name for name in re.findall(r"Convert<shop::(\w+)>", text)] == ["Tree", "Leaf", "Branch"]


# A C header includes the one that names a reference, and declares it only when that header needs this one back.
def test_a_c_header_declares_a_reference_only_when_two_headers_need_each_other(tmp_path):
    source = "callback Changed(id: int32): void; interface Cart { watch(changed: Changed): void; owner(): Buyer; } interface Buyer { cart(): Cart; }"
    Compiler.from_file(module(tmp_path / "module", source)).generate("c", tmp_path / "out")
    cart = (tmp_path / "out/c/shop/cart.h").read_text(encoding="utf-8")

    assert "#include <shop/changed.h>" in cart and "shop_changed_ref;" not in cart
    assert "#include <shop/buyer.h>" not in cart and cart.count("typedef polyglue_token shop_buyer_ref;") == 1


# The files of a module are the same whichever language asks for them, so one app can build several bundles together.
@pytest.mark.parametrize("target", ["c", "java", "kotlin", "dart", "wasm", "objc", "python", "csharp", "swift"])
def test_every_target_writes_the_same_cpp_files(tmp_path, target):
    source = "enum Size { Small = 1 } record Item { name: string; size: Size; } callback Changed(item: Item): void; interface Cart +cpp { static create(): Cart; watch(changed: Changed): void; items(): list<Item>; }"
    compiler = Compiler.from_file(module(tmp_path / "module", source))
    files = compiler.generate("cpp", tmp_path / "cpp")
    compiler.generate(target, tmp_path / target)

    assert len(files) > 6 and all((tmp_path / "cpp" / name).read_bytes() == (tmp_path / target / name).read_bytes() for name in files)
