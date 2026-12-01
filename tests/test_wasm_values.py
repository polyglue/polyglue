from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/wasm/checks/module.yaml"


def generate(tmp_path: Path) -> tuple[str, str, str]:
    bundle = tmp_path / "bundle"
    Compiler.from_file(EXAMPLE).generate("wasm", bundle)
    return tuple((bundle / f"polyglue-wasm.{extension}").read_text(encoding="utf-8") for extension in ("mjs", "d.mts", "cpp"))


def test_wasm_constants_are_exact_frozen_exports(tmp_path):
    js, types, _ = generate(tmp_path)

    assert "export const SMALLEST = -9223372036854775808n;" in js
    assert "export const LARGEST = 18446744073709551615n;" in js
    assert "export const RATIO = 0.10000000149011612;" in js
    assert "export const NEGATIVE_ZERO = -0.0;" in js
    assert 'export const GREETING = "ol\\u00e1";' in js
    assert "export const ENABLED = true;" in js
    assert "export const DEFAULT_MODE = -7;" in js
    assert "export const WRITE_ACCESS = 2;" in js
    assert 'export const NAMES = Object.freeze(["a", "b"]);' in js
    assert "export const SAMPLES = Object.freeze([1, -2, 3]);" in js
    assert "export const MODES = Object.freeze([1, 0]);" in js
    assert "export declare const SMALLEST: bigint;" in types
    assert "export declare const DEFAULT_MODE: Mode;" in types
    assert "export declare const SAMPLES: ReadonlyArray<number>;" in types
    assert "export declare const MODES: ReadonlyArray<Mode>;" in types


def test_wasm_enum_and_flags_lists_check_every_element_in_both_directions(tmp_path):
    js, types, _ = generate(tmp_path)

    assert 'inputValues.writeScalarList(0, polyglueArg1, "Int32Array", (item) => polyglueRequireMode(item), PolyGlueStatus.InvalidArgument);' in js
    assert 'outputValues.readCheckedList(0, "Uint32Array", polyglueRequireAccess)' in js
    assert 'outputValues.writeScalarList(0, value, "Int32Array", (item) => polyglueRequireMode(item), PolyGlueStatus.InvalidDescriptor);' in js
    assert "modes(polyglueArg1: ReadonlyArray<Mode>): ReadonlyArray<Mode>;" in types


def test_wasm_results_are_tagged_objects_and_discriminated_unions(tmp_path):
    js, types, cpp = generate(tmp_path)

    assert "login(polyglueArg1: string): { readonly ok: true; readonly value: number } | { readonly ok: false; readonly error: Denial };" in types
    assert "reset(polyglueArg1: string): { readonly ok: true } | { readonly ok: false; readonly error: Failure };" in types
    assert "decodeResult(output[0], () => Object.freeze({ ok: true }), () => Object.freeze({ ok: false, error: polyglueReadFailure(output, 1, outputValues) }))" in js
    assert "const polyglueResult = requireResult(value); if (polyglueResult.ok) { output[0] = 0n; output[1] = BigInt.asUintN(64, BigInt(requireInteger(polyglueResult.value, 32, true))); }" in js
    assert "decodeResult, encodeFloat" in js and "requireRecord, requireResult }" in js
    assert "writePolyglueChecksResult4VoidValueFailure" in cpp


def test_wasm_still_rejects_lists_of_records(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: shelf}\nsources: [shelf.idl]\n", encoding="utf-8")
    (tmp_path / "shelf.idl").write_text("record Book { pages: int32; } interface Library { books(): list<Book>; }", encoding="utf-8")

    with pytest.raises(SemanticError, match="Lists of records"):
        Compiler.from_file(config).validate("wasm")
