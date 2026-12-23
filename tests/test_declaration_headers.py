import re
from pathlib import Path

import pytest
from native_headers import read_header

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


def included(path: Path) -> list[str]:
    return re.findall(r'^#include "([^"]+)"$', path.read_text(encoding="utf-8"), flags=re.MULTILINE)


def test_every_declaration_has_a_header_that_includes_what_it_needs(tmp_path):
    Compiler.from_file(module(tmp_path / "module", SHOP)).generate("cpp", tmp_path / "out")
    folder = tmp_path / "out/shop"

    assert {"size.h", "item.h", "cart.h", "customer.h", "changed.h", "constants.h", "item-page.h"} <= {path.name for path in folder.glob("*.h")}
    assert {path.stem for path in folder.glob("*.h")} == {path.stem for path in folder.glob("*.hpp")}
    assert included(folder / "size.h") == [] and included(folder / "size.hpp") == ["size.h"]
    assert included(folder / "item.hpp") == ["item.h", "size.hpp"]
    assert included(folder / "constants.hpp") == ["constants.h", "size.hpp", "optional-size.hpp"]
    assert included(folder / "changed.hpp") == ["changed.h", "item.hpp"]

    # Interfaces that name each other need one header, and the header of the second one leads to it.
    assert "class Customer {" in (folder / "cart.hpp").read_text(encoding="utf-8") and included(folder / "customer.hpp") == ["cart.hpp"]


def test_the_umbrella_header_lists_each_header_after_the_ones_it_needs(tmp_path):
    compiler = Compiler.from_file(module(tmp_path / "module", SHOP))
    compiler.generate("cpp", tmp_path / "out")
    compiler.generate("cpp", tmp_path / "again")
    order = [Path(name).name for name in included(tmp_path / "out/shop.hpp") if name.startswith("shop/")]

    for index, name in enumerate(order):
        needed = [item for item in included(tmp_path / "out/shop" / name) if item.endswith(".hpp")]
        assert set(needed) <= set(order[:index])

    assert all(path.read_bytes() == (tmp_path / "again" / path.relative_to(tmp_path / "out")).read_bytes() for path in (tmp_path / "out/shop").iterdir())


def test_an_attached_bundle_never_puts_the_declaration_folder_on_the_include_path(tmp_path):
    Compiler.from_file(module(tmp_path / "module", "record Time { value: int32; }")).generate("c", tmp_path / "out")

    assert (tmp_path / "out/shop/time.h").is_file()
    assert "FUNCTION_LIST_DIR}/shop" not in (tmp_path / "out/polyglue-integration.cmake").read_text(encoding="utf-8")


def test_a_header_includes_another_module_only_when_it_names_it(tmp_path):
    module(tmp_path / "base", "record User { id: uint64; } record Box<T> { value: T; } interface Named { name(): string; }", "base", "  cpp: {include_prefix: app}\n")
    source = "import base as base;\nrecord Order { user: base.User; }\nrecord Plain { id: int32; }\ninterface Boxes { box(): base.Box<int32>; }\ninterface Member : base.Named { age(): int32; }\n"
    config = module(tmp_path / "order", source, "order")
    config.write_text(config.read_text(encoding="utf-8") + "dependencies: {base: {path: ../base/module.yaml}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")

    naming = {path.stem for path in (tmp_path / "out/order").glob("*.hpp") if "#include <app/base.hpp>" in path.read_text(encoding="utf-8")}
    assert {"order", "member"} <= naming and "plain" not in naming
    assert "struct Box<int32_t>" in read_header(tmp_path / "out/order.hpp")


def test_declarations_that_would_share_a_file_are_rejected(tmp_path):
    compiler = Compiler.from_file(module(tmp_path / "module", "record Constants { id: int32; } const Limit: int32 = 3;"))

    with pytest.raises(SemanticError, match="shop_constants and the constants give the same header constants.h. Rename one declaration or set @c.name"):
        compiler.generate("c", tmp_path / "out")

    assert not (tmp_path / "out").exists()


def test_a_module_folder_never_mixes_with_the_system_headers(tmp_path):
    source = "record Types { id: int32; }"

    with pytest.raises(SemanticError, match="Module sys writes its declaration headers to the folder sys"):
        Compiler.from_file(module(tmp_path / "plain", source, "sys")).generate("c", tmp_path / "out")

    Compiler.from_file(module(tmp_path / "prefixed", source, "sys", "  c: {include_prefix: app}\n")).generate("c", tmp_path / "out")
    assert (tmp_path / "out/include/app/sys/types.h").is_file()


def test_a_stored_callback_can_name_a_callback_of_another_header(tmp_path):
    source = "callback Inner(value: int32): int32; callback Outer(inner: Inner): void; record Job { outer: Outer; } interface Runner { run(job: Job): void; }"
    Compiler.from_file(module(tmp_path / "module", source)).generate("cpp", tmp_path / "out")

    assert included(tmp_path / "out/shop/outer.hpp") == ["outer.h", "inner.hpp"]
    assert included(tmp_path / "out/shop/job.hpp") == ["job.h", "outer.hpp"]


def test_a_record_and_the_callback_it_holds_share_a_header_when_they_name_each_other(tmp_path):
    source = "callback Finished(job: Job): int32; record Job { finished: optional<Finished>; stopped: optional<Finished>; } interface Runner { run(job: Job): int32; }"
    Compiler.from_file(module(tmp_path / "module", source)).generate("cpp", tmp_path / "out")
    header = (tmp_path / "out/shop/job.hpp").read_text(encoding="utf-8")

    # The record is declared first, then the callback that takes it, once for both fields, and then the record that holds the callback.
    assert header.count("using Finished = ") == 1
    assert header.index("struct Job;") < header.index("using Finished = ") < header.index("struct Job {")


@pytest.mark.parametrize("target", ["java", "kotlin", "dart", "wasm", "objc", "python", "csharp"])
def test_the_copies_of_a_c_header_in_one_app_agree(tmp_path, target):
    source = "enum Size { Small = 1 } record Item { name: string; size: Size; } callback Changed(item: Item): void; interface Cart +cpp { static create(): Cart; watch(changed: Changed): void; items(): list<Item>; }"
    compiler = Compiler.from_file(module(tmp_path / "module", source))
    compiler.generate("cpp", tmp_path / "cpp")
    compiler.generate(target, tmp_path / target)
    copies = [path.relative_to(tmp_path / "cpp") for path in (tmp_path / "cpp/shop.h", *(tmp_path / "cpp/shop").glob("*.h"))]

    # A source can reach one header through the C++ bundle and the next one through another bundle, so equal guards must hold equal declarations.
    assert len(copies) > 4 and all((tmp_path / "cpp" / name).read_bytes() == (tmp_path / target / name).read_bytes() for name in copies)
