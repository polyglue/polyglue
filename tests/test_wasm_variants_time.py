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


def test_wasm_variants_are_frozen_tagged_objects_and_a_discriminated_union(tmp_path):
    js, types, glue = generate(tmp_path)

    assert '    Circle: (value) => polyglueRequireShape({ tag: "Circle", value }),' in js
    assert '    Point: () => polyglueRequireShape({ tag: "Point" }),' in js
    assert '            return globalThis.Object.freeze({ tag: "Badge", value: requireRecord(input.value, polyglueFailureInstances, "Failure") });' in js
    assert '            throw new globalThis.TypeError("Unknown Shape case");' in js
    assert '            return globalThis.Object.freeze({ tag: "Label", value: values.readText(offset + 1) });' in js
    assert "            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);" in js
    assert "            words[offset] = 2n;" in js
    assert "    this.shape = polyglueRequireShape(polyglueField5);" in js
    assert 'export type Shape = { readonly tag: "Circle"; readonly value: number } | { readonly tag: "Label"; readonly value: string } | { readonly tag: "Badge"; readonly value: Failure } | { readonly tag: "Point" };' in types
    assert '    Point(): globalThis.Extract<Shape, { readonly tag: "Point" }>;' in types
    assert "static ::polyglue::Status readChecksShape(" in glue


def test_wasm_variants_carry_interface_references_through_the_call_exchange(tmp_path):
    js, _, _ = generate(tmp_path)

    assert '            return globalThis.Object.freeze({ tag: "Owner", value: requireObject(input.value, "Planner") });' in js
    assert '            return globalThis.Object.freeze({ tag: "Owner", value: polyglueReadPlanner(exchange, words, offset + 1) });' in js
    assert "function polyglueWriteHolder(input, words, offset, values, invalid, exchange) {" in js
    assert "polyglueWriteHolder(polyglueArg1, input, 0, inputValues, PolyGlueStatus.InvalidArgument, polyglueExchange);" in js


def test_wasm_dates_are_calendar_wrappers_and_instants_and_durations_are_bigint(tmp_path):
    js, types, _ = generate(tmp_path)

    assert "export { PolyGlue, PolyGlueDate, PolyGlueError, PolyGlueStatus, PolyGlueTimestamp, ServiceRegistry };" in js
    assert "    this.day = PolyGlueDate.require(polyglueField2);" in js
    assert "    this.at = requireInteger(polyglueField3, 64, true);" in js
    assert "words[offset + 1] = globalThis.BigInt.asUintN(64, globalThis.BigInt(PolyGlueDate.require(value.day).epochDays));" in js
    assert "PolyGlueDate.decode(words[offset + 1])" in js
    assert "decodeInteger(words[offset + 2], 64, true)" in js
    assert "    readonly day: PolyGlueDate;" in types
    assert "    readonly length: bigint;" in types
    assert "    shift(day: PolyGlueDate, at: bigint, length: bigint): bigint;" in types
    assert "    static toDate(microseconds: bigint): globalThis.Date;" in types


@pytest.mark.parametrize("name", ["PolyGlueDate", "PolyGlueTimestamp"])
def test_wasm_reserves_the_time_helper_names(tmp_path, name):
    module = tmp_path / "module"
    module.mkdir()
    (module / "names.idl").write_text(f"record {name} {{ value: int32; }}\n", encoding="utf-8")
    (module / "module.yaml").write_text("module:\n  name: names\nsources: [names.idl]\ntargets:\n  wasm: {}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=f"reserve the JavaScript type name: {name}"):
        Compiler.from_file(module / "module.yaml").generate("wasm", tmp_path / "out")
