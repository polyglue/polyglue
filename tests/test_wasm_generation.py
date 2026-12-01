import json

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_wasm_emits_shared_abi_bindings_with_exact_scalar_and_record_adapters(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Scalar { id: uint64; } record Sample { scalar: Scalar; delta: int16; } interface Probe { echo(input: Sample): Sample; select(value: int64): uint64; reset(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    bundle = tmp_path / "bundle"
    native = tmp_path / "native"

    assert compiler.validate("wasm").module == ("demo",)
    assert compiler.generate("wasm", bundle) == ("polyglue-native.h", "polyglue-abi.json", "polyglue-wasm.cpp", "polyglue-wasm.mjs", "polyglue-wasm.d.mts", "polyglue-integration.cmake")
    compiler.generate("c", native)

    assert (bundle / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    js = (bundle / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "requireInteger(polyglueField1, 64, false)" in js
    assert "decodeInteger(words[offset + 1], 16, true)" in js
    assert "export async function loadBindings" in js
    assert "globalThis.BigInt.asUintN(64, globalThis.BigInt(requireInteger(polyglueArg1, 64, true)))" in js
    types = (bundle / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "readonly id: bigint;" in types
    assert "readonly delta: number;" in types
    assert "echo(input: Sample): Sample;" in types
    assert "reset(): void;" in types
    assert "export interface Bindings {\n    readonly services: Services;\n}" in types
    assert "return globalThis.Object.freeze({ services, [polyglueBridgeKey]: bridge });" in js
    wasm = (bundle / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "polyglue_wasm_invoke_polyglue_demo_call_probe_echo" in wasm
    assert "polyglue_wasm_bind_" not in wasm
    assert "polyglue_wasm_check_contract_demo(std::uint64_t first" in wasm
    assert 'export const polyglueContract = globalThis.Object.freeze({ entry: "_polyglue_wasm_check_contract_demo", words: globalThis.Object.freeze([' in js
    assert 'provider->call(2, input, output, nullptr, nullptr, details, "demo.Probe.reset")' in wasm
    assert "std::array<std::uint64_t, 2> input" in wasm
    manifest = json.loads((bundle / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/wasm/wasm-bridge.mjs" in manifest["files"]
    assert "support/wasm/wasm-provider.cpp" in manifest["files"]
    assert not (native / "support/wasm").exists()
    assert not (bundle / "support/jni").exists()


def test_wasm_generates_checked_nominal_values_and_type_brands(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "enum Mode { Low = -2147483648, Normal = 7 } flags Access { Read = 1, Remote = 2147483648 } record Sample { mode: Mode; access: Access; } interface Probe { echo(input: Sample): Sample; select(mode: Mode, access: Access): Mode; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    wasm = tmp_path / "wasm"
    compiler.generate("wasm", wasm)
    compiler.generate("c", tmp_path / "c")

    assert (wasm / "polyglue-native.h").read_bytes() == (tmp_path / "c/polyglue-native.h").read_bytes()
    js = (wasm / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "export const Mode = globalThis.Object.freeze" in js
    assert "Low: -2147483648" in js
    assert "Remote: 2147483648" in js
    assert "polyglueRequireMode(decodeInteger(words[offset + 0], 32, true))" in js
    assert "globalThis.BigInt.asUintN(32, globalThis.BigInt(polyglueRequireAccess(polyglueArg2)))" in js
    types = (wasm / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "export type Mode = (-2147483648 | 7) & { readonly [polyglueModeBrand]: void };" in types
    assert "export type Access = number & { readonly [polyglueAccessBrand]: void };" in types
    bridge = (wasm / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "static_cast<std::uint64_t>(input.data()[1]) > 4294967295ULL" in bridge


@pytest.mark.parametrize("source", ["record Services { id: uint64; }", "interface Probe { close(): void; }", "interface Probe { then(): void; }", "flags Bindings { Read = 1 }"])
def test_wasm_rejects_names_that_conflict_with_the_runtime(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    output = tmp_path / "output"

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("wasm", output)

    assert raised.value.code == "WASM_NAME_COLLISION"
    assert not output.exists()


# Generated code reaches JavaScript globals through globalThis, so user types may take their names, and only the bundle's own exports collide.
def test_wasm_user_types_may_shadow_javascript_globals_and_private_support_names(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Object { id: uint64; tags: set<string>; } flags Error { Read = 1 } record Map { data: bytes; } record FieldValue { id: int32; } record PolyGlueValue { id: int32; } record WasmBridge { items: list<Object>; } interface Promise { put(value: Map): WasmBridge; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("wasm", tmp_path / "wasm")
    js = (tmp_path / "wasm/polyglue-wasm.mjs").read_text(encoding="utf-8")
    types = (tmp_path / "wasm/polyglue-wasm.d.mts").read_text(encoding="utf-8")

    assert "export class Object {" in js and "export class Map {" in js and "export class WasmBridge {" in js
    assert "import { WasmBridge as polyglueWasmBridge }" in js and "new globalThis.WeakSet()" in js and "new globalThis.Uint8Array(this.#data)" in js
    assert "export class PolyGlueError extends globalThis.Error {" in types and "readonly data: globalThis.Uint8Array;" in types and "readonly items: globalThis.ReadonlyArray<Object>;" in types


def test_wasm_values_use_typed_accessors_and_shared_c_descriptors(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Packet { content: bytes; label: string; } interface Store { echo(input: Packet): Packet; upload(input: bytes): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    wasm = tmp_path / "wasm"
    compiler.generate("wasm", wasm)
    compiler.generate("c", tmp_path / "c")

    assert (wasm / "polyglue-native.h").read_bytes() == (tmp_path / "c/polyglue-native.h").read_bytes()
    types = (wasm / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "readonly content: globalThis.Uint8Array;" in types
    assert "readonly label: string;" in types
    js = (wasm / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "this.#content = snapshotBytes(polyglueField1)" in js
    assert "return new globalThis.Uint8Array(this.#content)" in js

    bridge = (wasm / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "references->copy(offset + 0, POLYGLUE_VALUE_BYTES, value.content)" in bridge
    assert "references->copy(offset + 1, POLYGLUE_VALUE_UTF8, value.label)" in bridge


def test_wasm_optional_values_distinguish_null_omission_and_undefined(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Filter { attachment: optional<bytes>; label: string; enabled: optional<bool>; } interface Store { select(input: optional<Filter>): optional<Filter>; limit(value: optional<int32>): optional<int32>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "wasm"
    native = tmp_path / "c"
    compiler.generate("wasm", output)
    compiler.generate("c", native)
    assert (output / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    types = (output / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "constructor(label: string);" in types
    assert "options: { attachment?: globalThis.Uint8Array | null; enabled?: boolean | null }" in types
    assert "readonly attachment: globalThis.Uint8Array | null;" in types
    assert "select(input: Filter | null): Filter | null;" in types
    js = (output / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert 'globalThis.Object.hasOwn(options, "attachment") ? options.attachment : null' in js
    assert "decodeOptional(words[offset + 0], () => values.readBytes(offset + 0 + 1))" in js
    assert 'invoke(retained, "_polyglue_wasm_invoke_polyglue_demo_call_store_limit", 2, 2, false, false,' in js


def test_wasm_generates_scalar_arrays_with_typed_defaults_and_shared_c_descriptors(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Sample { switches: array<bool> = [true, false]; maxima: array<uint64> = [18446744073709551615]; samples: optional<array<float32>> = null; } interface Probe { echo(input: Sample): Sample; wide(input: array<uint64>): array<uint64>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "wasm"
    native = tmp_path / "c"
    compiler.generate("wasm", output)
    compiler.generate("c", native)

    assert (output / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    types = (output / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "readonly switches: globalThis.Uint8Array;" in types
    assert "readonly samples: globalThis.Float32Array | null;" in types
    assert "wide(input: globalThis.BigUint64Array): globalThis.BigUint64Array;" in types
    js = (output / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "new globalThis.Uint8Array([1, 0])" in js
    assert "new globalThis.BigUint64Array([18446744073709551615n])" in js
    assert "return new globalThis.BigUint64Array(this.#maxima)" in js
    assert '"bool"' in js
    assert 'outputValues.readArray(0, "BigUint64Array")' in js
    bridge = (output / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "references->array<uint8_t>" in bridge
    assert "references->borrowArray<uint64_t>" in bridge
    assert "references->copyArray<float>" in bridge
