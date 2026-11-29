import json

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_dart_emits_native_package_with_exact_types_and_shared_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: sample_tools}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "module sample_tools; record Value { lower: int64; upper: uint64; index: int16; } record Nest { value: Value; } interface Probe { read(value: Nest): Nest; add(value: uint64, count: uint32): int64; reset(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    dart = tmp_path / "dart-bundle"
    native = tmp_path / "native-bundle"

    assert compiler.validate("dart").module == ("sample_tools",)
    paths = compiler.generate("dart", dart)
    compiler.generate("c", native)

    assert (dart / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    assert "dart/pubspec.yaml" in paths
    assert "name: polyglue_generated_sample_tools" in (dart / "dart/pubspec.yaml").read_text(encoding="utf-8")
    src = dart / "dart/lib/src"
    record = (src / "pg_sample_tools_value_value.dart").read_text(encoding="utf-8")
    assert "final BigInt upper;" in record
    assert "final int index;" in record
    assert "checkedBigInt(value.upper, false).toSigned(64).toInt()" in record
    assert "decodeInt(words[offset + 2], 16, true)" in record
    interface = (src / "pg_sample_tools_interface_probe.dart").read_text(encoding="utf-8")
    assert "Nest read(Nest value);" in interface
    assert "BigInt add(BigInt value, int count);" in interface
    assert "void reset();" in interface
    bridge = (dart / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "pg_dart_check_contract(std::uint64_t first" in bridge
    assert "const pg_dart::Entry entry(attachment);" in bridge

    manifest = json.loads((dart / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/dart/dart-target.cmake" in manifest["files"]
    assert "dart/lib/src/support/dart_bridge.dart" in manifest["files"]
    assert not (dart / "support/dart/runtime").exists()
    assert not (native / "support/dart").exists()


@pytest.mark.parametrize("source", ["record NativeBindings { id: int64; }", "record Value { hashCode: int32; }", "interface Probe { toString(): int32; }"])
def test_dart_rejects_generated_name_collisions_before_publication(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(f"module demo; {source}", encoding="utf-8")
    output = tmp_path / "bundle"

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("dart", output)

    assert raised.value.code == "DART_NAME_COLLISION"
    assert not output.exists()
