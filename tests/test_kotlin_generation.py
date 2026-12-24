import json

import pytest
from generated_files import body
from native_headers import header_declarations

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_kotlin_and_jni_share_the_c_contract_and_preserve_nested_integer_widths(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo_tools}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Part { id: uint64; } record Box { item: Part; object: int16; } interface Store { roundTrip(item: Box, count: uint32): Box; reset(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    result = tmp_path / "bundle"
    native = tmp_path / "c"

    assert compiler.validate("kotlin").module == ("demo_tools",)
    paths = compiler.generate("kotlin", result)
    compiler.generate("c", native)

    assert header_declarations(result / "demo-tools.h") == header_declarations(native / "demo-tools.h")
    kotlin = result / "kotlin/demo_tools"
    assert set(paths) == {
        "demo-tools.h",
        "demo-tools/part.h",
        "demo-tools/box.h",
        "demo-tools/store.h",
        "polyglue-abi.json",
        "demo-tools-kotlin.cpp",
        "polyglue-integration.cmake",
        "polyglue-integration.gradle",
        *(f"kotlin/demo_tools/{name}.kt" for name in ("Part", "Box", "Store", "StoreBinding", "StoreRegistry", "StoreWeakRef")),
    }
    assert "val `id`: kotlin.ULong" in (kotlin / "Part.kt").read_text(encoding="utf-8")
    assert "val `object`: kotlin.Short" in (kotlin / "Box.kt").read_text(encoding="utf-8")
    assert "fun `roundTrip`(`item`: Box, `count`: kotlin.UInt): Box" in (kotlin / "Store.kt").read_text(encoding="utf-8")
    assert "kotlin.LongArray(3)" in (kotlin / "StoreBinding.kt").read_text(encoding="utf-8")
    shim = (result / "demo-tools-kotlin.cpp").read_text(encoding="utf-8")
    assert "Java_demo_1tools_StoreBinding_nativeBind" in shim
    assert 'provider->call(1, input, output, 0, 0, send, receive, nullptr, nullptr, details, "demo_tools.Store.reset")' in shim

    manifest = json.loads((result / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/jni/owner.cpp" in manifest["files"]
    assert "support/jvm/polyglue/support/PolyGlueProvider.java" in manifest["files"]
    assert "support/kotlin/ServiceRegistry.kt" in manifest["files"]
    assert not (result / "support/swift").exists()
    assert not (native / "support/jni").exists()


@pytest.mark.parametrize(
    ("body", "code"),
    [
        ("record DemoConstants { value: int64; }\nconst Limit: int32 = 1;", "KOTLIN_NAME_COLLISION"),
        ("interface Store { release(): void; }", "KOTLIN_NAME_COLLISION"),
        ("interface Store +cpp { static wait(): void; }", "KOTLIN_NAME_COLLISION"),
        ("record StoreRegistry { value: int64; } interface Store { reset(): void; }", "KOTLIN_NAME_COLLISION"),
        ("record Large { " + " ".join(f"f{index}: int64;" for index in range(121)) + " }", "KOTLIN_PARAMETER_LIMIT"),
        ("record Atom { " + " ".join(f"f{index}: int32;" for index in range(86)) + " } interface Store { consume(a: Atom, b: Atom, c: Atom): void; }", "KOTLIN_BRIDGE_LIMIT"),
    ],
)
def test_kotlin_profile_rejects_jvm_conflicts_and_excessive_values_before_publishing(tmp_path, body, code):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(body, encoding="utf-8")
    output = tmp_path / "output"

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate("kotlin", output)

    assert raised.value.code == code
    assert not output.exists()


def test_kotlin_generates_closed_nominal_values_and_checks_jni_word_widths(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    idl = "enum Mode { Default = -2147483648, Current = 7 } flags Rights { None = 0, High = 2147483648 } record Request { mode: Mode; rights: Rights; } interface Store { configure(item: Request): Request; }"
    (tmp_path / "demo.idl").write_text(idl, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "bundle"
    compiler.generate("kotlin", output)
    compiler.generate("c", tmp_path / "native")

    assert header_declarations(output / "demo.h") == header_declarations(tmp_path / "native/demo.h")
    kotlin = output / "kotlin/demo"
    assert "`DEFAULT`(-2147483648)" in (kotlin / "Mode.kt").read_text(encoding="utf-8")
    assert "public val `HIGH`: Rights = Rights(2147483648u)" in (kotlin / "Rights.kt").read_text(encoding="utf-8")
    bridge = (kotlin / "Request.kt").read_text(encoding="utf-8")
    assert "Mode.fromRawValue(words[offset + 0].toInt())" in bridge
    assert "Rights.fromBits(words[offset + 1].toUInt())" in bridge
    assert "words[offset + 0] = value.`mode`.rawValue.toUInt().toLong()" in bridge
    shim = (output / "demo-kotlin.cpp").read_text(encoding="utf-8")
    assert "static_cast<std::uint64_t>(words[offset + 1]) > 4294967295ULL" in shim
    assert "static_cast<std::uint32_t>(value.mode)" in shim


def test_kotlin_package_override_keeps_the_logical_module_and_c_contract(tmp_path):
    config = tmp_path / "module.yaml"
    manifest = "module: {name: demo_tools}\nsources: [records.idl, service.idl]\n"
    config.write_text(manifest, encoding="utf-8")
    (tmp_path / "records.idl").write_text("record Request { value: int32; }", encoding="utf-8")
    (tmp_path / "service.idl").write_text("interface Store { configure(input: Request): void; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    compiler.generate("kotlin", tmp_path / "default")

    config.write_text(manifest + "targets: {kotlin: {package: com.example.store_bindings}}\n", encoding="utf-8")
    project_config = tmp_path / "polyglue.yaml"
    project_config.write_text("modules: [module.yaml]\n", encoding="utf-8")
    compiler = Compiler.from_file(project_config)
    output = tmp_path / "custom"
    paths = compiler.generate("kotlin", output)

    assert "kotlin/com/example/store_bindings/Store.kt" in paths
    assert "kotlin/com/example/store_bindings/Request.kt" in paths
    assert body((output / "kotlin/com/example/store_bindings/Store.kt").read_text(encoding="utf-8")).startswith("package `com`.`example`.`store_bindings`\n")
    assert "Java_com_example_store_1bindings_StoreBinding_nativeBind" in (output / "demo-tools-kotlin.cpp").read_text(encoding="utf-8")
    assert header_declarations(output / "demo-tools.h") == header_declarations(tmp_path / "default/demo-tools.h")
    assert compiler.validate("kotlin").module == ("demo_tools",)


def test_kotlin_regeneration_retires_files_it_no_longer_emits_without_losing_edits(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = tmp_path / "demo.idl"
    source.write_text("record First { id: uint64; } record Kept { id: uint64; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    root = tmp_path / "output"
    compiler.generate("kotlin", root)
    kotlin = root / "kotlin/demo"
    edited = kotlin / "First.kt"
    edited.write_text("edited", encoding="utf-8")
    source.write_text("record Second { id: uint64; }", encoding="utf-8")

    manifest = (root / "polyglue-manifest.json").read_bytes()

    # Gradle compiles the whole folder, so nothing is written while a retired file is still in it.
    with pytest.raises(SemanticError, match=r"First\.kt and 1 more.*--cleanup-retired") as raised:
        compiler.generate("kotlin", root)

    assert raised.value.code == "OUTPUT_RETIRED" and raised.value.span.source_name == edited.as_posix()

    with pytest.raises(SemanticError, match=r"First\.kt, .*It was edited"):
        compiler.generate("kotlin", root, cleanup_retired=True)

    assert edited.read_text(encoding="utf-8") == "edited"
    assert (kotlin / "Kept.kt").is_file() and (root / "polyglue-manifest.json").read_bytes() == manifest

    edited.unlink()
    compiler.generate("kotlin", root, cleanup_retired=True)

    assert {path.name for path in kotlin.glob("*.kt")} & {"First.kt", "Kept.kt", "Second.kt"} == {"Second.kt"}
    assert json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))["retired"] == {}


def test_kotlin_values_share_the_c_contract_and_snapshot_record_arrays(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: data_store}\nsources: [messages.idl]\n", encoding="utf-8")
    source = "record Binary { payload: bytes; } record Message { body: Binary; label: string; } interface Store { echo(input: Message, label: string): Message; cloneBytes(input: bytes): bytes; }"
    (tmp_path / "messages.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    kotlin = tmp_path / "kotlin"
    native = tmp_path / "native"
    compiler.generate("kotlin", kotlin)
    compiler.generate("c", native)

    assert header_declarations(kotlin / "data-store.h") == header_declarations(native / "data-store.h")
    package = kotlin / "kotlin/data_store"
    model = (package / "Binary.kt").read_text(encoding="utf-8")
    binding = (package / "StoreBinding.kt").read_text(encoding="utf-8")
    shim = (kotlin / "data-store-kotlin.cpp").read_text(encoding="utf-8")
    assert "val `payload`: kotlin.ByteArray" in model
    assert "private val `storedPayload` = PolyGlueSnapshot.copy(`payload`)" in model
    assert "get() = PolyGlueSnapshot.copy(`storedPayload`)" in model
    assert "polyglue.support.kotlin.encodeText(`label`, 1)" in binding
    assert "references.write(offset + 0, ::polyglue::abi::valueBytes, value.payload)" in shim
    assert "references.write(offset + 1, ::polyglue::abi::valueUtf8, value.label)" in shim


def test_kotlin_async_bindings_export_suspend_methods_and_share_native_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Item { title: string; data: bytes; } interface Player { async play(url: string): void; async echo(input: Item): Item; pause(): void; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    kotlin = tmp_path / "kotlin"
    native = tmp_path / "c"
    compiler.generate("kotlin", kotlin)
    compiler.generate("c", native)

    assert header_declarations(kotlin / "demo.h") == header_declarations(native / "demo.h")
    source_dir = kotlin / "kotlin/demo"
    interface = (source_dir / "Player.kt").read_text(encoding="utf-8")
    binding = (source_dir / "PlayerBinding.kt").read_text(encoding="utf-8")
    bridge = (kotlin / "demo-kotlin.cpp").read_text(encoding="utf-8")
    assert "suspend fun `play`(`url`: kotlin.String): kotlin.Unit" in interface
    assert "fun `pause`(): kotlin.Unit" in interface
    assert "scope: kotlinx.coroutines.CoroutineScope" in binding
    assert "CoroutineProvider.dispatch" in binding
    assert "SuspendConsumer.await" in binding
    assert "internal object PlayerBinding" in binding
    assert "fun connect" not in binding and "private fun bind(" in binding
    assert (kotlin / "support/kotlin/CoroutineProvider.kt").is_file()
    assert not (native / "support/kotlin").exists()
    assert "demo_player_echo_complete" in bridge
    assert "polyglue_async_execution_end(execution, nullptr)" in bridge
    assert "_echo_observing(" in bridge
    assert "_echo_deliver(" in bridge
    assert "PlayerBinding_nativeInvoke" in bridge
    assert (kotlin / "support/kotlin/SuspendConsumer.kt").is_file()


def test_kotlin_business_results_export_typed_branches_in_both_directions(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Item { title: string; } enum Rejection { Failed = 1 } interface Service { async load(): Result<Item, Rejection>; async reset(): Result<void, string>; verify(): Result<int32, int32>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    kotlin = tmp_path / "kotlin"
    native = tmp_path / "c"
    compiler.generate("kotlin", kotlin)
    compiler.generate("c", native)

    assert header_declarations(kotlin / "demo.h") == header_declarations(native / "demo.h")
    source_dir = kotlin / "kotlin/demo"
    interface = (source_dir / "Service.kt").read_text(encoding="utf-8")
    results = (source_dir / "polyglue-results.kt").read_text(encoding="utf-8")
    bridge = (kotlin / "demo-kotlin.cpp").read_text(encoding="utf-8")
    assert "PolyGlueResult<Item, Rejection>" in interface
    assert "PolyGlueResult<kotlin.Unit, kotlin.String>" in interface
    assert "PolyGlueResult.Success(kotlin.Unit)" in results
    assert "readDemoResult4ItemRejection(output.data(), 0, references, buffers.data(), ::polyglue::Status::InvalidDescriptor, value)" in bridge
    assert "writeDemoResult4ItemRejection(value, words.data(), 0, bytes)" in bridge
    assert "writeDemoResult5Int32Int32(nativeResult, output.data(), 0, outputValues)" in bridge
    assert (kotlin / "support/kotlin/PolyGlueResult.kt").is_file()


def test_kotlin_optionals_preserve_presence_in_records_calls_and_results(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Asset { file: optional<bytes>; score: optional<float32>; } interface Store { async load(id: optional<int32>): optional<Asset>; verify(input: optional<Asset>): Result<optional<int32>, optional<string>>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    kotlin = tmp_path / "kotlin"
    native = tmp_path / "native"
    compiler.generate("kotlin", kotlin)
    compiler.generate("c", native)

    assert header_declarations(kotlin / "demo.h") == header_declarations(native / "demo.h")
    directory = kotlin / "kotlin/demo"
    assert "suspend fun `load`(`id`: kotlin.Int?): Asset?" in (directory / "Store.kt").read_text(encoding="utf-8")
    record = (directory / "Asset.kt").read_text(encoding="utf-8")
    assert "`file`: kotlin.ByteArray? = null" in record
    assert "get() = PolyGlueSnapshot.copy(`storedFile`)" in record
    optional = (directory / "polyglue-optionals.kt").read_text(encoding="utf-8")
    assert "0L -> null" in optional
    assert "1L -> polyglue.support.kotlin.decodeBytes(polyglue.support.Values.slot(bytes, offset + 1))" in optional
    assert "else -> throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidDescriptor)" in optional
    results = (directory / "polyglue-results.kt").read_text(encoding="utf-8")
    assert "polyglueWrite_demo_optional_int32(value.value, words, offset + 1)" in results
    bridge = (kotlin / "demo-kotlin.cpp").read_text(encoding="utf-8")
    assert "value = demo_optional_bytes_none();" in bridge
    assert "value = demo_optional_bytes_some(payload);" in bridge
