import json
import re

import pytest
from native_headers import header_declarations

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
    assert compiler.generate("wasm", bundle) == ("demo.h", "polyglue-abi.json", "demo/scalar.h", "demo/sample.h", "demo/probe.h", "demo-wasm.cpp", "demo.mjs", "demo.d.mts", "polyglue-integration.cmake")
    compiler.generate("c", native)

    assert header_declarations(bundle / "demo.h") == header_declarations(native / "demo.h")
    js = (bundle / "demo.mjs").read_text(encoding="utf-8")
    assert "requireInteger(polyglueField1, 64, false)" in js
    assert "decodeInteger(words[offset + 1], 16, true)" in js
    assert 'import { PolyGlue, ServiceRegistry, descendantOf, polyglueRuntime, proxyOwners } from "./support/wasm/polyglue.mjs";' in js
    assert "globalThis.BigInt.asUintN(64, globalThis.BigInt(requireInteger(polyglueArg1, 64, true)))" in js
    types = (bundle / "demo.d.mts").read_text(encoding="utf-8")
    assert "readonly id: bigint;" in types
    assert "readonly delta: number;" in types
    assert "echo(input: Sample): Sample;" in types
    assert "reset(): void;" in types
    assert "export declare const PolyGlue: { load(wasm?: string | globalThis.URL, options?: globalThis.Record<string, unknown>): globalThis.Promise<void>; close(): void };" in types
    assert "export declare const ServiceRegistry: ServiceRegistry;" in types
    assert 'const bridge = polyglueRuntime("demo");\n        bridge.checkContract(polyglueContract);' in js
    wasm = (bundle / "demo-wasm.cpp").read_text(encoding="utf-8")
    assert "polyglue_wasm_invoke_demo_probe_echo" in wasm
    assert "polyglue_wasm_bind_" not in wasm
    assert "polyglue_wasm_check_contract_demo(std::uint64_t first" in wasm
    assert 'const polyglueContract = globalThis.Object.freeze({ entry: "_polyglue_wasm_check_contract_demo", words: globalThis.Object.freeze([' in js
    assert "export const polyglueContract" not in js and "export { polyglue" not in js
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

    assert header_declarations(wasm / "demo.h") == header_declarations(tmp_path / "c/demo.h")
    js = (wasm / "demo.mjs").read_text(encoding="utf-8")
    assert "export const Mode = globalThis.Object.freeze" in js
    assert "Low: -2147483648" in js
    assert "Remote: 2147483648" in js
    assert "polyglueRequireMode(decodeInteger(words[offset + 0], 32, true))" in js
    assert "globalThis.BigInt.asUintN(32, globalThis.BigInt(polyglueRequireAccess(polyglueArg2)))" in js
    types = (wasm / "demo.d.mts").read_text(encoding="utf-8")
    assert "export type Mode = (-2147483648 | 7) & { readonly [polyglueModeBrand]: void };" in types
    assert "export type Access = number & { readonly [polyglueAccessBrand]: void };" in types
    bridge = (wasm / "demo-wasm.cpp").read_text(encoding="utf-8")
    assert "static_cast<std::uint64_t>(input.data()[1]) > 4294967295ULL" in bridge


@pytest.mark.parametrize(
    "source",
    [
        "record ServiceRegistry { id: uint64; }",
        "interface Probe { release(): void; }",
        "interface Probe { then(): void; }",
        "flags PolyGlue { Read = 1 }",
        "record Probe { equals: bool; }",
        "record Probe { constructor: int32; }",
        "record PolyGlueData { id: int32; }",
        "record PolyGlueWeakRef { id: int32; }",
        'enum Mode { @javascript.name("fromRawValue") @typescript.name("fromRawValue") Raw = 0 }',
        'flags Access { @javascript.name("combine") @typescript.name("combine") Join = 1 }',
        'flags Access { @javascript.name("fromBits") @typescript.name("fromBits") Bits = 1 }',
        "record Box<T> { item: T; } specialize Box<int32> as PolyGlueStatus;",
    ],
)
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
    js = (tmp_path / "wasm/demo.mjs").read_text(encoding="utf-8")
    types = (tmp_path / "wasm/demo.d.mts").read_text(encoding="utf-8")

    assert "export class Object {" in js and "export class Map {" in js and "export class WasmBridge {" in js
    assert "new globalThis.WeakSet()" in js and "new globalThis.Uint8Array(this.#data)" in js
    assert "export class PolyGlueError extends globalThis.Error {" in types and "readonly data: globalThis.Uint8Array;" in types and "readonly items: globalThis.ReadonlyArray<Object>;" in types


# A binding declared twice stops the whole module from loading, so the names the generator adds never meet the ones a user can write.
def test_wasm_private_names_do_not_collide_with_declared_types(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "interface Owners { total(): int32; } record ReadBox { size: int32; } interface BoxInstances { count(): int32; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("wasm", tmp_path / "wasm")
    declared = re.findall(r"^(?:export )?(?:const|let|class|function) (\w+)", (tmp_path / "wasm/demo.mjs").read_text(encoding="utf-8"), re.MULTILINE)

    assert "polyglueInstancesReadBox" in declared and "polyglueReadBoxInstances" in declared
    assert sorted(declared) == sorted(set(declared))


# An argument that cannot be decoded fails the operation, so its caller receives the message and the arguments decoded before it are released.
def test_wasm_async_providers_decode_their_arguments_inside_the_operation(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text("record Trip { days: int32; } interface Guide +js { async plan(trip: Trip, stops: int32): int32; }", encoding="utf-8")
    Compiler.from_file(config).generate("wasm", tmp_path / "wasm")
    js = (tmp_path / "wasm/demo.mjs").read_text(encoding="utf-8")

    assert "() => provider.plan(polyglueReadTrip(" in js and "polyglueArgument" not in js


def test_wasm_values_use_typed_accessors_and_shared_c_descriptors(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Packet { content: bytes; label: string; } interface Store { echo(input: Packet): Packet; upload(input: bytes): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    wasm = tmp_path / "wasm"
    compiler.generate("wasm", wasm)
    compiler.generate("c", tmp_path / "c")

    assert header_declarations(wasm / "demo.h") == header_declarations(tmp_path / "c/demo.h")
    types = (wasm / "demo.d.mts").read_text(encoding="utf-8")
    assert "readonly content: globalThis.Uint8Array;" in types
    assert "readonly label: string;" in types
    js = (wasm / "demo.mjs").read_text(encoding="utf-8")
    assert "this.#content = snapshotBytes(polyglueField1)" in js
    assert "return new globalThis.Uint8Array(this.#content)" in js

    bridge = (wasm / "demo-wasm.cpp").read_text(encoding="utf-8")
    assert "references->copy(offset + 0, ::polyglue::abi::valueBytes, value.content)" in bridge
    assert "references->copy(offset + 1, ::polyglue::abi::valueUtf8, value.label)" in bridge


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
    assert header_declarations(output / "demo.h") == header_declarations(native / "demo.h")
    types = (output / "demo.d.mts").read_text(encoding="utf-8")
    assert "constructor(label: string);" in types
    assert "options: { attachment?: globalThis.Uint8Array | null; enabled?: boolean | null }" in types
    assert "readonly attachment: globalThis.Uint8Array | null;" in types
    assert "select(input: Filter | null): Filter | null;" in types
    js = (output / "demo.mjs").read_text(encoding="utf-8")
    assert 'globalThis.Object.hasOwn(options, "attachment") ? options.attachment : null' in js
    assert "decodeOptional(words[offset + 0], () => values.readBytes(offset + 0 + 1))" in js
    assert 'invoke(retained, "_polyglue_wasm_invoke_demo_store_limit", 2, 2, false, false,' in js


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

    assert header_declarations(output / "demo.h") == header_declarations(native / "demo.h")
    types = (output / "demo.d.mts").read_text(encoding="utf-8")
    assert "readonly switches: globalThis.Uint8Array;" in types
    assert "readonly samples: globalThis.Float32Array | null;" in types
    assert "wide(input: globalThis.BigUint64Array): globalThis.BigUint64Array;" in types
    js = (output / "demo.mjs").read_text(encoding="utf-8")
    assert "new globalThis.Uint8Array([1, 0])" in js
    assert "new globalThis.BigUint64Array([18446744073709551615n])" in js
    assert "return new globalThis.BigUint64Array(this.#maxima)" in js
    assert '"bool"' in js
    assert 'outputValues.readArray(0, "BigUint64Array")' in js
    bridge = (output / "demo-wasm.cpp").read_text(encoding="utf-8")
    assert "references->array<uint8_t>" in bridge
    assert "references->borrowArray<uint64_t>" in bridge
    assert "references->copyArray<float>" in bridge
