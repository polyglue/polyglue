import json

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_wasm_emits_shared_abi_bindings_with_exact_scalar_and_record_adapters(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "module demo; record Scalar { id: uint64; } record Sample { scalar: Scalar; delta: int16; } interface Probe { echo(input: Sample): Sample; select(value: int64): uint64; reset(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    bundle = tmp_path / "bundle"
    native = tmp_path / "native"

    assert compiler.validate("wasm").module == ("demo",)
    assert compiler.generate("wasm", bundle) == ("polyglue-native.h", "polyglue-wasm.cpp", "polyglue-wasm.mjs", "polyglue-wasm.d.mts")
    compiler.generate("c", native)

    assert (bundle / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    js = (bundle / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "requireInteger(_field1, 64, false)" in js
    assert "decodeInteger(words[offset + 1], 16, true)" in js
    assert "export async function loadBindings" in js
    assert "BigInt.asUintN(64, BigInt(requireInteger(_arg1, 64, true)))" in js
    types = (bundle / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "readonly id: bigint;" in types
    assert "readonly delta: number;" in types
    assert "echo(_arg1: Sample): Sample;" in types
    assert "reset(): void;" in types
    wasm = (bundle / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "pg_wasm_invoke_pg_demo_call_probe_echo" in wasm
    assert "pg_wasm_check_contract(std::uint64_t first" in wasm
    assert "const contract = [" in js
    assert "provider->call(2, input, output)" in wasm
    assert "std::array<std::uint64_t, 2> input" in wasm
    manifest = json.loads((bundle / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/wasm/wasm-bridge.mjs" in manifest["files"]
    assert "support/wasm/wasm-provider.cpp" in manifest["files"]
    assert not (native / "support/wasm").exists()
    assert not (bundle / "support/jni").exists()


@pytest.mark.parametrize("source", ["record Object { id: uint64; }", "interface Probe { close(): void; }", "interface Probe { then(): void; }"])
def test_wasm_rejects_names_that_conflict_with_the_runtime(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(f"module demo; {source}", encoding="utf-8")
    output = tmp_path / "output"

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("wasm", output)

    assert raised.value.code == "WASM_NAME_COLLISION"
    assert not output.exists()
