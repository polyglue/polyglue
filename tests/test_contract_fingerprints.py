from pathlib import Path

from polyglue.canonical_encoding import canonical_bytes, canonical_digest
from polyglue.compiler import Compiler
from polyglue.native_contract import module_abi
from polyglue.native_plan import NativePlan

GOLDEN = {
    "demo.Greeter": "a3ad3153133dafc6b3e63cc7bd880201fec7a0733f4f343f3b89702243c8200d",
    "demo.Registry": "f25f7c2c7599cea393784eccfe3207c3f92bf9764ac6a6386d621c11aa1d4fe4",
    "demo.User": "4a89361e80b9309d4a12ebd4e0eb71aec452cf2868704aae0f39499fd96e5568",
    "demo.demo.Page<demo.Page<int32>>": "c1229af9458bf4134bf5c104740cc541209c27dc917a7093d47c4a96dd00a7cd",
    "demo.demo.Page<demo.User>": "13463287bdc6cc6706e2bbf3bb72af1af15772cae2bcca69c7ec81fbcccb834c",
    "demo.demo.Page<int32>": "03e40d537d0fea0b7533a7fc12a4596e402828e3dce8acf8de064baf4c2e97f2",
}
DECLARATIONS = ("enum State { Open = 1, Closed = 2 }", "record Item { state: State; count: int32 = 3; label: optional<string>; }", "interface Store { save(item: Item): optional<Item>; async load(): list<State>; }")


def plan(root: Path, declarations: tuple[str, ...] = DECLARATIONS, settings: str = "") -> NativePlan:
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
    reordered = plan(tmp_path / "reordered", (" ".join(reversed(DECLARATIONS)),))
    renamed = plan(tmp_path / "renamed", settings="targets: {c: {prefix: app}, cpp: {namespace: app::store}}\n")
    expected = digests(original)

    assert list(expected) == ["demo.Item", "demo.State", "demo.Store"]
    assert expected["demo.Store"][2] == "2d649f307f5e881c016316d748a792bcca971c1530a93957631bfb82db2ffe93"
    assert len({value for values in expected.values() for value in values}) == 12
    assert digests(reordered) == expected
    assert module_abi(reordered) == module_abi(original)
    assert {name: values[:3] for name, values in digests(renamed).items()} == {name: values[:3] for name, values in expected.items()}
    assert all(digests(renamed)[name][3] != values[3] for name, values in expected.items())
    assert renamed.interfaces[0].contract == original.interfaces[0].contract


def test_contract_changes_reach_every_root_that_includes_them(tmp_path):
    expected = digests(plan(tmp_path / "original"))
    swapped = digests(plan(tmp_path / "swapped", (DECLARATIONS[0], "record Item { count: int32 = 3; state: State; label: optional<string>; }", DECLARATIONS[2])))
    default = digests(plan(tmp_path / "default", (DECLARATIONS[0], DECLARATIONS[1].replace("= 3", "= 4"), DECLARATIONS[2])))
    member = digests(plan(tmp_path / "member", (DECLARATIONS[0].replace("Closed = 2", "Closed = 3"), *DECLARATIONS[1:])))

    for changed in (swapped, default):
        assert changed["demo.State"] == expected["demo.State"]
        assert all(changed[name][0] == expected[name][0] for name in expected)
        assert all(changed[name][1:3] != expected[name][1:3] for name in ("demo.Item", "demo.Store"))

    assert all(member[name][1:3] != expected[name][1:3] for name in expected)


# An object never answers a static operation, so a changed one keeps the contract of the objects and changes the one of the module.
def test_static_operations_have_a_contract_of_their_own(tmp_path):
    source = "interface Store +cpp { static open(id: int32): Store; count(): int32; }"
    original = plan(tmp_path / "original", (source,))
    changed = plan(tmp_path / "changed", (source.replace("id: int32", "id: int64"),))

    assert original.interfaces[0].contract == changed.interfaces[0].contract
    assert module_abi(original) != module_abi(changed)
    assert digests(original)["demo.Store"] == digests(changed)["demo.Store"]


def test_mutually_recursive_interfaces_have_distinct_order_independent_digests(tmp_path):
    declarations = ("interface Greeter { peer(): Registry; }", "record Badge { owner: Greeter; }", "interface Registry { wrap(greeter: Greeter): Badge; }")
    original = digests(plan(tmp_path / "original", declarations))
    reordered = digests(plan(tmp_path / "reordered", (" ".join(reversed(declarations)),)))

    assert reordered == original
    assert len({values[2] for values in original.values()}) == 3


# Golden values protect the encoding itself: a change of any of them breaks every consumer that recorded a digest.
def test_golden_digests_of_recursive_and_generic_declarations(tmp_path):
    declarations = (
        "record Page<T> { items: list<T>; next: optional<string>; }",
        "record User { name: string; }",
        "specialize Page<User> as UserPage;",
        "specialize Page<Page<int32>> as Nested;",
        "interface Greeter { peer(): Registry; page(): Page<User>; nested(): Page<Page<int32>>; }",
        "interface Registry { wrap(greeter: Greeter): Greeter; }",
    )
    original = digests(plan(tmp_path / "original", declarations))
    reordered = digests(plan(tmp_path / "reordered", (" ".join(reversed(declarations)),)))

    assert reordered == original
    assert {name: values[2] for name, values in original.items()} == GOLDEN
