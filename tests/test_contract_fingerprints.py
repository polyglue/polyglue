from pathlib import Path

from polyglue.canonical_encoding import canonical_bytes, canonical_digest
from polyglue.compiler import Compiler
from polyglue.native_contract import contract_words
from polyglue.native_plan import NativePlan

_DECLARATIONS = ("enum State { Open = 1, Closed = 2 }", "record Item { state: State; count: int32 = 3; label: optional<string>; }", "interface Store { save(item: Item): optional<Item>; async load(): list<State>; }")


def plan(root: Path, declarations: tuple[str, ...] = _DECLARATIONS, settings: str = "") -> NativePlan:
    root.mkdir()
    sources = []

    for index, declaration in enumerate(declarations):
        source = f"part-{index}.idl"
        (root / source).write_text(declaration, encoding="utf-8")
        sources.append(source)

    config = root / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [{', '.join(sources)}]\n{settings}", encoding="utf-8")
    return Compiler.from_file(config).validate("cpp")


def digests(native_plan: NativePlan) -> dict[str, tuple[str, str, str, str]]:
    return {".".join(item.identity): (item.logical.hex(), item.semantic.hex(), item.abi.hex(), item.public.hex()) for item in native_plan.fingerprints}


def test_canonical_encoding_is_typed_length_delimited_and_domain_separated():
    assert canonical_bytes((None, True, False, -1, 128, "é", b"\x00")).hex() == "4c000000074e54464900000001ff490000000200805300000002c3a9420000000100"
    assert canonical_bytes(("ab", "c")) != canonical_bytes(("a", "bc"))
    assert canonical_bytes(1) != canonical_bytes(True)
    assert canonical_digest("abi", 1) != canonical_digest("semantic", 1)


def test_golden_digests_ignore_declaration_order_files_and_generated_names(tmp_path):
    original = plan(tmp_path / "original")
    reordered = plan(tmp_path / "reordered", (" ".join(reversed(_DECLARATIONS)),))
    renamed = plan(tmp_path / "renamed", settings="targets: {c: {prefix: app}, cpp: {namespace: app::store}}\n")
    expected = digests(original)

    assert list(expected) == ["demo.Item", "demo.State", "demo.Store"]
    assert expected["demo.Store"][2] == "2d649f307f5e881c016316d748a792bcca971c1530a93957631bfb82db2ffe93"
    assert len({value for values in expected.values() for value in values}) == 12
    assert digests(reordered) == expected
    assert contract_words(reordered) == contract_words(original)
    assert {name: values[:3] for name, values in digests(renamed).items()} == {name: values[:3] for name, values in expected.items()}
    assert all(digests(renamed)[name][3] != values[3] for name, values in expected.items())
    assert renamed.interfaces[0].contract == original.interfaces[0].contract
    assert renamed.interfaces[0].operations[1].async_contract == original.interfaces[0].operations[1].async_contract


def test_contract_changes_reach_every_root_that_includes_them(tmp_path):
    expected = digests(plan(tmp_path / "original"))
    swapped = digests(plan(tmp_path / "swapped", (_DECLARATIONS[0], "record Item { count: int32 = 3; state: State; label: optional<string>; }", _DECLARATIONS[2])))
    default = digests(plan(tmp_path / "default", (_DECLARATIONS[0], _DECLARATIONS[1].replace("= 3", "= 4"), _DECLARATIONS[2])))
    member = digests(plan(tmp_path / "member", (_DECLARATIONS[0].replace("Closed = 2", "Closed = 3"), *_DECLARATIONS[1:])))

    for changed in (swapped, default):
        assert changed["demo.State"] == expected["demo.State"]
        assert all(changed[name][0] == expected[name][0] for name in expected)
        assert all(changed[name][1:3] != expected[name][1:3] for name in ("demo.Item", "demo.Store"))

    assert all(member[name][1:3] != expected[name][1:3] for name in expected)


def test_mutually_recursive_interfaces_have_distinct_order_independent_digests(tmp_path):
    declarations = ("interface Greeter { peer(): Registry; }", "record Badge { owner: Greeter; }", "interface Registry { wrap(greeter: Greeter): Badge; }")
    original = digests(plan(tmp_path / "original", declarations))
    reordered = digests(plan(tmp_path / "reordered", (" ".join(reversed(declarations)),)))

    assert reordered == original
    assert len({values[2] for values in original.values()}) == 3
