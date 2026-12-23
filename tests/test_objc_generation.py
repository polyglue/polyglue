import json

import pytest
from generated_files import body
from native_headers import header_declarations

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_objc_emits_importable_record_headers_and_uses_the_c_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: device_tools}\nsources: [service.idl]\n", encoding="utf-8")
    source = "record Item { id: uint64; } record Box { count: int16; item: Item; } interface Reader { load(input: Box): Box; offset(): int64; reset(): void; }"
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    objc = tmp_path / "objc"
    c = tmp_path / "c"

    assert compiler.validate("objc").module == ("device_tools",)
    paths = compiler.generate("objc", objc)
    compiler.generate("c", c)

    assert header_declarations(objc / "device-tools.h") == header_declarations(c / "device-tools.h")
    assert "objc/module.modulemap" in paths
    umbrella = (objc / "objc/device-tools-objc.h").read_text(encoding="utf-8")
    assert '"device-tools-item.h"' in umbrella
    model = (objc / "objc/device-tools-box.h").read_text(encoding="utf-8")
    assert "NS_SWIFT_NAME(Box)" in model
    assert "@property (nonatomic, readonly, strong) DeviceToolsItem *item;" in model
    assert "NS_SWIFT_NAME(init(count:item:))" in model
    implementation = (objc / "objc/device-tools-box.mm").read_text(encoding="utf-8")
    assert "if (field2 == nil)" in implementation
    assert "polyglue::ObjcConversion<device_tools_item>::fromObjc(value.item)" in implementation
    interface = (objc / "objc/device-tools-reader.h").read_text(encoding="utf-8")
    assert "- (nullable DeviceToolsBox *)load:(DeviceToolsBox *)input error:" in interface
    assert "- (BOOL)offsetWithResult:(int64_t *)result error:" in interface
    assert "NS_SWIFT_NAME(reset())" in interface

    manifest = json.loads((objc / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/objc/objc-provider.mm" in manifest["files"]
    assert not (objc / "support/swift").exists()
    assert not (c / "support/objc").exists()


def test_objc_emits_typed_nominal_declarations_and_boundary_conversions(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [service.idl]\n", encoding="utf-8")
    source = "enum Mode { Default = -2147483648 } flags Access { Read = 1, High = 2147483648 } record Settings { mode: Mode; access: Access; } interface Store { select(mode: Mode, access: Access): Mode; }"
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "generated"
    compiler.generate("objc", output)
    compiler.generate("c", tmp_path / "native")

    assert header_declarations(output / "demo.h") == header_declarations(tmp_path / "native/demo.h")
    objc = output / "objc"
    assert "NS_CLOSED_ENUM(int32_t, DemoMode)" in (objc / "demo-mode.h").read_text(encoding="utf-8")
    assert "DemoAccessHigh NS_SWIFT_NAME(High) = 2147483648u" in (objc / "demo-access.h").read_text(encoding="utf-8")
    record = (objc / "demo-settings.h").read_text(encoding="utf-8")
    assert '#import "demo-mode.h"' in record
    assert "DemoAccess access;" in record
    interface = (objc / "demo-store.mm").read_text(encoding="utf-8")
    assert "static_cast<DemoMode>(arg1)" in interface
    assert "static_cast<demo_access>(arg2)" in interface
    assert "*result = static_cast<DemoMode>(nativeResult);" in interface


@pytest.mark.parametrize(("option", "expected_module", "expected_prefix"), [("module: AppDemo", "AppDemo", "Demo"), ("prefix: Example", "Demo", "Example"), ('module: AppDemo, prefix: ""', "AppDemo", "")])
def test_objc_module_and_prefix_are_independent(tmp_path, option, expected_module, expected_prefix):
    config = tmp_path / "module.yaml"
    manifest = "module: {name: demo}\nsources: [service.idl]\n"
    config.write_text(manifest + f"targets: {{objc: {{{option}}}}}\n", encoding="utf-8")
    (tmp_path / "service.idl").write_text("record Item { id: uint64; } interface Reader { load(input: Item): Item; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "output"
    compiler.generate("objc", output)
    compiler.generate("c", tmp_path / "native")

    assert header_declarations(output / "demo.h") == header_declarations(tmp_path / "native/demo.h")
    assert body((output / "objc/module.modulemap").read_text(encoding="utf-8")).startswith(f"module {expected_module} {{")
    assert f"@interface {expected_prefix}Item : NSObject" in (output / "objc/demo-item.h").read_text(encoding="utf-8")
    reader = (output / "objc/demo-reader.h").read_text(encoding="utf-8")
    assert f"@interface {expected_prefix}ReaderService : NSObject" in reader
    assert "polyglue_" not in reader


def test_objc_headers_import_the_support_class_of_a_type_at_any_depth(tmp_path):
    source = """
    record Album { photos: list<map<string, DataRef>>; }
    variant Shelf { Empty; Photo: optional<DataRef>; }
    interface Camera +cpp { shoot(): Result<DataRef, string>; stop(tokens: optional<DataRef>): void; }
    callback Watch(token: CancellationToken, photo: DataRef): void;
    interface Studio +cpp { watch(watch: Watch): void; }
    """
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [service.idl]\n", encoding="utf-8")
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")
    objc = tmp_path / "generated/objc"
    Compiler.from_file(tmp_path / "module.yaml").generate("objc", tmp_path / "generated")
    data = "#import <polyglue/objc-data.h>"
    watch = (objc / "demo-watch.h").read_text(encoding="utf-8")

    assert data in (objc / "demo-album.h").read_text(encoding="utf-8")
    assert data in (objc / "demo-shelf.h").read_text(encoding="utf-8")
    assert data in watch and "#import <polyglue/objc-cancellation.h>" in watch
    assert all(data in header.read_text(encoding="utf-8") for header in objc.glob("demo-*result*.h"))
    assert "objc-data" not in (objc / "demo-studio.h").read_text(encoding="utf-8")


def test_objc_members_named_like_other_declarations_stay_distinct(tmp_path):
    source = "record Value { owner: string; storedOwner: string; storedOwnerValue: string; rows: list<array<int32>>; } enum State { nil = 0, Idle = 1 } interface Service { load(nil: int32): State; }"
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")

    for name, swift_names in (("named", "true"), ("plain", "false")):
        config = tmp_path / f"{name}.yaml"
        config.write_text(f"module: {{name: demo}}\nsources: [service.idl]\ntargets:\n  objc: {{swift_names: {{enabled: {swift_names}}}}}\n", encoding="utf-8")
        Compiler.from_file(config).generate("objc", tmp_path / name)

    named = tmp_path / "named/objc"
    record = (named / "demo-value.mm").read_text(encoding="utf-8")

    assert "@synthesize owner = storedOwnerValueValue;" in record
    assert "@synthesize storedOwner = storedStoredOwner;" in record
    assert "@synthesize storedOwnerValue = storedStoredOwnerValue;" in record
    assert 'DemoStateNil __attribute__((swift_name("Nil"))) = 0,' in (named / "demo-state.h").read_text(encoding="utf-8")
    assert "DemoStateNil = 0," in (tmp_path / "plain/objc/demo-state.h").read_text(encoding="utf-8")
    assert "(int32_t)nil " not in (named / "demo-service.h").read_text(encoding="utf-8")
    assert "capture.requireObject(value, [DemoInt32Array class]);" in (named / "records-private.h").read_text(encoding="utf-8")


@pytest.mark.parametrize(
    ("module", "source", "message"),
    [
        ("demo", "record Value { hash: uint64; }", "property conflicts"),
        ("demo", "record Value { newOwner: uint64; }", "property conflicts"),
        ("demo", "record Value { retainCount: uint64; }", "property conflicts"),
        ("demo", "record Value { nil: uint64; }", "nil is a macro in Objective-C, so it cannot name the field Value.nil"),
        ("demo", "variant Value { self: int32; }", "variant case"),
        ("demo", "variant Value { Nil: int32; }", "nil is a macro in Objective-C, so it cannot name the variant case Value.Nil"),
        ("demo", "interface Service { put(id: int32, nil: int32): void; }", "nil is a macro in Objective-C, so it cannot name the parameter nil of Service.put"),
        ("demo", "interface Service { subscript(id: int32): int32; }", "Swift imports no Objective-C method named subscript"),
        ("demo", "interface Service { copyRecord(): int64; }", "ARC method family"),
        ("demo", "record Foundation { id: uint64; }", "Swift importer name"),
        ("poly_glue_objc", "record Provider { id: uint64; }", "Swift importer name"),
        ("foundation", "record Account { id: uint64; }", "Apple SDK module"),
        ("demo", 'enum Mode { SelectState = 0 } @c.name("picker") flags ModeSelect { State = 1 }', "nominal symbol is already used"),
        ("demo", "enum Store { Connect = 0 } interface StoreConnect { reset(): void; }", "nominal symbol is already used"),
        ("demo", "record Value { id: uint64 = 1; } record ValueOptions { value: bool; }", "options symbol is already used"),
        ("demo", "record BoolArray { value: array<bool>; }", "array symbol is already used"),
        ("demo", "interface Player { stop(): void; } interface PlayerService { reset(): void; }", "interface symbol is already used"),
    ],
)
def test_objc_rejects_generated_name_conflicts_before_publishing(tmp_path, module, source, message):
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: {module}}}\nsources: [service.idl]\n", encoding="utf-8")
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")
    output = tmp_path / "generated"

    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(config).generate("objc", output)

    assert raised.value.code == "OBJC_NAME_COLLISION"
    assert not output.exists()


def test_objc_values_use_foundation_types_and_own_their_results(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [service.idl]\n", encoding="utf-8")
    source = "record Packet { payload: bytes; text: string; } interface Reader { read(input: Packet): Packet; label(input: string): string; }"
    (tmp_path / "service.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    bundle = tmp_path / "objc"
    native = tmp_path / "c"
    compiler.generate("objc", bundle)
    compiler.generate("c", native)

    assert header_declarations(bundle / "demo.h") == header_declarations(native / "demo.h")
    model = (bundle / "objc/demo-packet.h").read_text(encoding="utf-8")
    implementation = (bundle / "objc/demo-reader.mm").read_text(encoding="utf-8")
    interface = (bundle / "objc/demo-reader.h").read_text(encoding="utf-8")
    assert "@property (nonatomic, readonly, copy) NSData *payload;" in model
    assert "@property (nonatomic, readonly, copy) NSString *text;" in model
    assert "(nullable NSString *)label:(NSString *)input error:" in interface
    assert "capture.capture(arg1)" in implementation
    assert "demo_packet_owned_clear" in implementation
    assert "polyglue_value_clear" in implementation


def test_objc_rejects_a_prefix_that_shadows_a_foundation_value_type(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [values.idl]\ntargets: {objc: {prefix: NS}}\n", encoding="utf-8")
    (tmp_path / "values.idl").write_text("record Data { payload: bytes; }", encoding="utf-8")

    with pytest.raises(SemanticError, match="Objective-C type conflicts"):
        Compiler.from_file(config).validate("objc")


def test_objc_optionals_use_nullable_objects_and_distinct_status_outputs(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "enum Mode { Off = 0 } record Options { choice: optional<Mode>; payload: optional<bytes>; measure: optional<float32>; } interface Store { read(): optional<Options>; echo(text: optional<string>): optional<string>; flag(input: optional<bool>): optional<uint64>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "objc"
    native = tmp_path / "c"
    compiler.generate("objc", output)
    compiler.generate("c", native)

    assert header_declarations(output / "demo.h") == header_declarations(native / "demo.h")
    objc = output / "objc"
    interface = (objc / "demo-store.h").read_text(encoding="utf-8")
    assert "- (BOOL)echo:(NSString * _Nullable)text result:(NSString * _Nullable * _Nonnull)result" in interface
    assert "- (BOOL)readWithResult:(DemoOptions * _Nullable * _Nonnull)result" in interface
    record = (objc / "demo-options.h").read_text(encoding="utf-8")
    assert "@property (nonatomic, readonly, nullable, copy) NSData *payload;" in record
    codecs = (objc / "records-private.h").read_text(encoding="utf-8")
    assert "capture.captureBoolean(value)" in codecs
    assert "capture.captureNumber<uint64_t>(value)" in codecs
    assert "demo_optional_string_none()" in codecs
    bridge = (objc / "demo-store.mm").read_text(encoding="utf-8")
    assert "*result = polyglue::ObjcConversion<demo_optional_string>::toObjc(nativeResult);" in bridge


def test_objc_arrays_use_immutable_typed_owners_and_the_same_c_abi(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = "record Values { switches: array<bool> = []; samples: optional<array<float32>> = [-0.0]; } interface Store { echo(input: Values): Values; wide(input: array<uint64>): array<uint64>; read(): optional<array<float32>>; }"
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "objc"
    native = tmp_path / "c"
    compiler.generate("objc", output)
    compiler.generate("c", native)

    assert header_declarations(output / "demo.h") == header_declarations(native / "demo.h")
    objc = output / "objc"
    header = (objc / "demo-array-uint64.h").read_text(encoding="utf-8")
    assert "NS_SWIFT_NAME(UInt64Array)" in header
    assert "initWithValues:(const uint64_t * _Nullable)" in header
    assert "- (uint64_t)valueAtIndex:" in header
    assert "- (BOOL)valueAtIndex:" in (objc / "demo-array-bool.h").read_text(encoding="utf-8")
    float_impl = (objc / "demo-array-float32.mm").read_text(encoding="utf-8")
    assert "polyglue::FloatWord::comparable(storedValues[index])" in float_impl
    assert "readArray<DemoFloat32Array, materialize>(owner, ::polyglue::abi::scalarF32)" in float_impl
    record = (objc / "demo-values.mm").read_text(encoding="utf-8")
    assert "std::array<uint8_t, 0>{}.data(), 0" in record
    assert "std::array<float, 1>{-0x0.0p+0f}.data(), 1" in record
    interface = (objc / "demo-store.h").read_text(encoding="utf-8")
    assert "- (nullable DemoUInt64Array *)wide:(DemoUInt64Array *)input" in interface
    assert "- (BOOL)readWithResult:(DemoFloat32Array * _Nullable * _Nonnull)result" in interface
