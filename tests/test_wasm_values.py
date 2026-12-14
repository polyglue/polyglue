from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/wasm/checks/module.yaml"


def generate(tmp_path: Path) -> tuple[str, str, str]:
    bundle = tmp_path / "bundle"
    Compiler.from_file(EXAMPLE).generate("wasm", bundle)
    stem = next(bundle.glob("*-wasm.cpp")).name.removesuffix("-wasm.cpp")
    return tuple((bundle / name).read_text(encoding="utf-8") for name in (f"{stem}.mjs", f"{stem}.d.mts", f"{stem}-wasm.cpp"))


def test_wasm_constants_are_exact_frozen_exports(tmp_path):
    js, types, _ = generate(tmp_path)

    assert "export const SMALLEST = -9223372036854775808n;" in js
    assert "export const LARGEST = 18446744073709551615n;" in js
    assert "export const RATIO = 0.10000000149011612;" in js
    assert "export const NEGATIVE_ZERO = -0.0;" in js
    assert 'export const GREETING = "ol\\u00e1";' in js
    assert "export const ENABLED = true;" in js
    assert "export const DEFAULT_AVAILABILITY = -7;" in js
    assert "export const WRITE_SHARING = 2;" in js
    assert 'export const NAMES = globalThis.Object.freeze(["a", "b"]);' in js
    assert "export const SAMPLES = globalThis.Object.freeze([1, -2, 3]);" in js
    assert "export const AVAILABILITIES = globalThis.Object.freeze([1, 0]);" in js
    assert "export declare const SMALLEST: bigint;" in types
    assert "export declare const DEFAULT_AVAILABILITY: Availability;" in types
    assert "export declare const SAMPLES: globalThis.ReadonlyArray<number>;" in types
    assert "export declare const AVAILABILITIES: globalThis.ReadonlyArray<Availability>;" in types


def test_wasm_enum_and_flags_lists_check_every_element_in_both_directions(tmp_path):
    js, types, _ = generate(tmp_path)

    assert 'inputValues.writeScalarList(0, polyglueArg1, "Int32Array", (item) => polyglueRequireAvailability(item), PolyGlueStatus.InvalidArgument);' in js
    assert 'outputValues.readCheckedList(0, "Uint32Array", polyglueRequireSharing)' in js
    assert 'outputValues.writeScalarList(0, value, "Int32Array", (item) => polyglueRequireAvailability(item), PolyGlueStatus.InvalidDescriptor);' in js
    assert "availabilities(input: globalThis.ReadonlyArray<Availability>): globalThis.ReadonlyArray<Availability>;" in types


def test_wasm_results_are_tagged_objects_and_discriminated_unions(tmp_path):
    js, types, cpp = generate(tmp_path)

    assert "login(user: string): { readonly ok: true; readonly value: number } | { readonly ok: false; readonly error: Denial };" in types
    assert "reset(user: string): { readonly ok: true } | { readonly ok: false; readonly error: Failure };" in types
    assert "decodeResult(output[0], () => globalThis.Object.freeze({ ok: true }), () => globalThis.Object.freeze({ ok: false, error: polyglueReadFailure(output, 1, outputValues) }))" in js
    assert "const polyglueResult = requireResult(value); if (polyglueResult.ok) { output[0] = 0n; output[1] = globalThis.BigInt.asUintN(64, globalThis.BigInt(requireInteger(polyglueResult.value, 32, true))); }" in js
    assert "decodeResult, decodeSet, decodeUuid, encodeFloat, encodeUuid" in js and "requireRecord, requireResult, requireSet, requireUuid, snapshotResult }" in js
    assert "writeChecksResult4VoidFailure" in cpp


# A result inside a record, an optional or a list is a frozen copy with a checked branch, read and written at its own offset, and each result codec is emitted once.
def test_wasm_results_cross_inside_records_optionals_and_lists(tmp_path):
    js, types, cpp = generate(tmp_path)

    assert "this.points = snapshotResult(polyglueField1, (item) => requireInteger(item, 32, true), (item) => polyglueRequireDenial(item));" in js
    assert "if (polygluePayload === null) { input[0] = 0n; } else { input[0] = 1n; { const polyglueResult = requireResult(polygluePayload); if (polyglueResult.ok) { input[0 + 1] = 0n;" in js
    assert "decodeOptional(input[0], () => decodeResult(input[0 + 1], () => globalThis.Object.freeze({ ok: true, value: decodeInteger(input[0 + 1 + 1], 32, true) })" in js
    assert "read: (polyglueWords, polyglueValues) => decodeResult(polyglueWords[0], () => globalThis.Object.freeze({ ok: true, value: decodeInteger(polyglueWords[1], 32, true) })" in js
    assert "pick(score: { readonly ok: true; readonly value: number } | { readonly ok: false; readonly error: Denial } | null)" in types
    assert cpp.count("static ::polyglue::Status readChecksResult5Int32Denial(") == 1


def test_wasm_lists_of_records_sets_and_maps_cross_packed_and_overloads_keep_their_javascript_names(tmp_path):
    js, types, cpp = generate(tmp_path)

    assert "values.writePacked(offset + 1, requireArray(value.books), { width: 5, slots: [0, 1, 2, 4], write: (polyglueItem, polyglueWords, polyglueValues) => { polyglueWriteBook(polyglueItem, polyglueWords, 0, polyglueValues, invalid); }, read: null });" in js
    assert "values.writePacked(offset + 1, requireSet(value.tags), { width: 1, slots: [0], write: (polyglueItem, polyglueWords, polyglueValues) => { polyglueValues.writeText(0, polyglueItem, invalid); }, read: null });" in js
    assert "decodeMap(outputValues.readPacked(0, { width: 2, slots: [], write: null, read: (polyglueWords, polyglueValues) => [polyglueRequireAvailability(decodeInteger(polyglueWords[0], 32, true)), decodeInteger(polyglueWords[1], 32, true)] }))" in js
    assert "this.#tags = requireKeys(polyglueField2, (key) => requireText(key));" in js
    assert "return new globalThis.Set(this.#tags);" in js and "return this.#grid.map((item) => item.slice());" in js
    assert "readonly books: globalThis.ReadonlyArray<Book>;" in types and "readonly ratings: globalThis.ReadonlyMap<string, number>;" in types
    assert "merge(left: globalThis.ReadonlySet<bigint>, right: globalThis.ReadonlySet<bigint>): globalThis.ReadonlySet<bigint>;" in types
    assert "findByCode(code: number): string;" in types and "findByTitle(title: string): number;" in types and "find(" not in types
    assert "static ::polyglue::Status readChecksListBook(" in cpp and "static ::polyglue::Status readChecksSetString(" in cpp
    assert "#include <polyglue/record-list-words.hpp>" in cpp


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Library { find(id: int32): int32; find(name: string): int32; }", "needs @javascript.name on every overload"),
        ('interface Library { @javascript.name("lookup") find(id: int32): int32; @javascript.name("lookup") find(name: string): int32; }', "Native identifier collision: lookup"),
        ("interface Greeter +cpp { greet(): string; } interface Desk +cpp { crew(): map<string, Greeter>; }", "whose elements hold interface references"),
    ],
)
def test_wasm_rejects_unnamed_overloads_colliding_names_and_lists_of_references(tmp_path, source, message):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: shelf}\nsources: [shelf.idl]\n", encoding="utf-8")
    (tmp_path / "shelf.idl").write_text(source, encoding="utf-8")

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).generate("wasm", tmp_path / "output")
