import json

import pytest

from polyglue.compiler import Compiler
from polyglue.native_contract import contract_words
from polyglue.semantic_error import SemanticError


def test_dart_emits_native_package_with_exact_types_and_shared_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: sample_tools}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Value { lower: int64; upper: uint64; index: int16; } record Nest { value: Value; } interface Probe { read(value: Nest): Nest; add(value: uint64, count: uint32): int64; reset(): void; }"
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
    config.write_text("module: {name: sample_tools}\nsources: [demo.idl]\ntargets: {dart: {package: sample_bindings}}\n", encoding="utf-8")
    compiler.generate("dart", tmp_path / "named-bundle")
    assert "name: sample_bindings" in (tmp_path / "named-bundle/dart/pubspec.yaml").read_text(encoding="utf-8")
    src = dart / "dart/lib/src"
    record = (src / "polyglue_sample_tools_value_value.dart").read_text(encoding="utf-8")
    assert "final BigInt upper;" in record
    assert "final int index;" in record
    assert "checkedBigInt(value.upper, false).toSigned(64).toInt()" in record
    assert "decodeInt(words[offset + 2], 16, true)" in record
    interface = (src / "polyglue_sample_tools_interface_probe.dart").read_text(encoding="utf-8")
    assert "Nest read(Nest value);" in interface
    assert "BigInt add(BigInt value, int count);" in interface
    assert "void reset();" in interface
    bridge = (dart / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "polyglue_dart_check_contract_sample_tools(std::uint64_t first" in bridge
    assert "const polyglue_dart::Entry entry(attachment);" in bridge

    manifest = json.loads((dart / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/dart/dart-target.cmake" in manifest["files"]
    assert "dart-support/lib/dart_bridge.dart" in manifest["files"]
    assert "dart-support/pubspec.yaml" in manifest["files"]
    assert not (dart / "support/dart/runtime").exists()
    assert not (native / "support/dart").exists()


def test_dart_generates_nominal_values_and_canonical_ffi_words(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "enum Mode { Low = -2147483648, Normal = 7 } flags Access { Read = 1, Remote = 2147483648 } record Sample { mode: Mode; access: Access; } interface Probe { echo(value: Sample): Sample; select(mode: Mode, access: Access): Mode; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    dart = tmp_path / "dart"
    native = tmp_path / "c"
    compiler.generate("dart", dart)
    compiler.generate("c", native)

    assert (dart / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    paths = dart / "dart/lib/src"
    assert "Low(-2147483648)" in (paths / "polyglue_demo_enum_mode.dart").read_text(encoding="utf-8")
    assert "Access._(2147483648)" in (paths / "polyglue_demo_flags_access.dart").read_text(encoding="utf-8")
    record = (paths / "polyglue_demo_value_sample.dart").read_text(encoding="utf-8")
    assert "import 'polyglue_demo_enum_mode.dart';" in record
    assert "Mode.fromRawValue(words[offset + 0].toSigned(32))" in record
    assert "Access.fromBits(words[offset + 1])" in record
    assert "words[offset + 0] = value.mode.rawValue.toUnsigned(32);" in record
    bridge = (dart / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "static_cast<std::uint32_t>(value.mode)" in bridge
    assert "static_cast<std::uint64_t>(arguments[1]) > 4294967295ULL" in bridge


def test_enum_only_artifact_digest_tracks_assignments_but_not_declaration_order(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = tmp_path / "demo.idl"
    compiler = Compiler.from_file(config)
    source.write_text("enum Mode { Low = -1, Normal = 7 }", encoding="utf-8")
    original = contract_words(compiler.validate("dart"))

    source.write_text("enum Mode { Normal = 7, Low = -1 }", encoding="utf-8")
    assert contract_words(compiler.validate("dart")) == original

    source.write_text("enum Mode { Normal = 8, Low = -1 }", encoding="utf-8")
    assert contract_words(compiler.validate("dart")) != original


@pytest.mark.parametrize("source", ["record NativeBindings { id: int64; }", "record Value { hashCode: int32; }", "interface Probe { toString(): int32; }", "enum NativeBindings { Default = 0 }", "record FieldValue { id: uint64 = 1; }"])
def test_dart_rejects_generated_name_collisions_before_publication(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    output = tmp_path / "bundle"

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("dart", output)

    assert raised.value.code == "DART_NAME_COLLISION"
    assert not output.exists()


def test_dart_values_share_the_c_abi_and_keep_binary_fields_independent(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Blob { value: bytes; } record Packet { body: Blob; label: string; } interface Store { echo(value: Packet): Packet; text(value: string): string; raw(value: bytes): bytes; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    result = tmp_path / "dart"
    native = tmp_path / "c"
    compiler.generate("dart", result)
    compiler.generate("c", native)

    assert (result / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    src = result / "dart/lib/src"
    record = (src / "polyglue_demo_value_blob.dart").read_text(encoding="utf-8")
    interface = (src / "polyglue_demo_interface_store.dart").read_text(encoding="utf-8")
    shim = (result / "polyglue-dart.cpp").read_text(encoding="utf-8")

    assert "_value = Uint8List.fromList(value)" in record
    assert "Uint8List get value => Uint8List.fromList(_value)" in record
    assert "String text(String value)" in interface
    assert "Uint8List raw(Uint8List value)" in interface
    assert "references->copy(offset + 0, POLYGLUE_VALUE_BYTES, value.value)" in shim
    assert "references->copy(offset + 1, POLYGLUE_VALUE_UTF8, value.label)" in shim


def test_dart_async_consumers_use_the_shared_native_contract(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Payload { text: string; data: bytes; } interface Probe { async send(payload: Payload): Payload; async reset(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    dart = tmp_path / "dart"
    native = tmp_path / "c"
    compiler.generate("dart", dart)
    compiler.generate("c", native)

    assert (dart / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    bindings = dart / "dart/lib/src"
    interface = (bindings / "polyglue_demo_interface_probe.dart").read_text(encoding="utf-8")
    library = (bindings / "native_bindings.dart").read_text(encoding="utf-8")
    adapter = (bindings / "polyglue_demo_interface_probe_adapter.dart").read_text(encoding="utf-8")
    bridge = (dart / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "Future<Payload> send(Payload payload);" in interface
    assert "Future<void> reset();" in interface
    assert "return makeProbeProxy(_bridge, owner);" in library
    assert "connectProbe" not in library and "openContext" not in library
    assert "return _bridge.invokeAsync" in adapter
    assert "polyglue_dart_start_polyglue_demo_call_probe_send" in bridge
    assert "polyglue_dart_take_polyglue_demo_call_probe_send" in bridge
    assert "polyglue_private_polyglue_demo_async_probe_send_deliver" in bridge


def test_dart_result_preserves_native_tags_for_both_binding_directions(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Session { id: string; } enum Fault { Invalid = 1 } interface Login { async start(): Result<Session, Fault>; async end(): Result<void, string>; } interface Proof { verify(input: bytes): Result<bytes, Fault>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    dart = tmp_path / "dart"
    native = tmp_path / "c"
    compiler.generate("dart", dart)
    compiler.generate("c", native)

    assert (dart / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    src = dart / "dart/lib/src"
    interface = (src / "polyglue_demo_interface_login.dart").read_text(encoding="utf-8")
    adapter = (src / "polyglue_demo_interface_proof_adapter.dart").read_text(encoding="utf-8")
    bridge = (dart / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "Future<Result<Session, Fault>> start()" in interface
    assert "Future<VoidResult<String>> end()" in interface
    assert "outputValues.writeBytes(1, value.value)" in adapter
    assert "output[0] = 1" in adapter
    assert "switch (output[0])" in adapter
    assert "writePolyglueDemoValueSession(value.payload.success, words, offset + 1, references)" in bridge
    assert "references->copy(offset + 1, POLYGLUE_VALUE_BYTES, value.payload.success)" in bridge


def test_dart_result_tag_counts_against_the_bridge_limit(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    fields = " ".join(f"f{index}: int32;" for index in range(256))
    source = f"record Wide {{ {fields} }} interface Probe {{ fetch(): Result<Wide, int32>; }}"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("dart")

    assert raised.value.code == "DART_BRIDGE_LIMIT"


def test_dart_optional_values_use_nullable_types_and_validate_active_payloads(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "enum Mode { Ready = 1 } record Filter { payload: optional<bytes>; name: string; mode: optional<Mode>; score: optional<float32>; } interface Probe { async find(query: optional<string>): optional<Filter>; } interface Selector { select(input: optional<Filter>): Result<optional<int32>, optional<bytes>>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "dart"
    native = tmp_path / "c"
    compiler.generate("dart", output)
    compiler.generate("c", native)

    assert (output / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    paths = output / "dart/lib/src"
    record = (paths / "polyglue_demo_value_filter.dart").read_text(encoding="utf-8")
    assert "Filter(String name, {Uint8List? payload, Mode? mode, double? score})" in record
    assert "payload == null ? null : Uint8List.fromList(payload)" in record
    assert "sameResultValue(score, other.score)" in record
    assert "name: switch" not in record
    assert "Future<Filter?> find(String? query);" in (paths / "polyglue_demo_interface_probe.dart").read_text(encoding="utf-8")
    assert "Result<int?, Uint8List?> select(Filter? input);" in (paths / "polyglue_demo_interface_selector.dart").read_text(encoding="utf-8")
    bridge = (output / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "value = polyglue_demo_optional_bytes_none();" in bridge
    assert "if (!references->has(offset + 1))" in bridge
    assert "std::uint32_t offset, [[maybe_unused]] polyglue::detail::ByteValues* references" in bridge
    assert "value = polyglue_demo_optional_bytes_some(payload);" in bridge
