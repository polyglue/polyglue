import json
from hashlib import sha256
from pathlib import Path

import pytest
from filelock import FileLock

from polyglue import generated_output
from polyglue.abi_inventory import AbiInventory
from polyglue.cli import main
from polyglue.compiler import Compiler
from polyglue.instance_naming import InstanceNaming
from polyglue.native_lowering import lower_native
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config
from polyglue.source_span import SourceSpan

SOURCE = """
record Outer { item: Inner; }
record Inner { account_id: uint64; }
interface Store { load(input: Outer, count: int16): Outer; reset(): void; }
"""


# A Swift bundle keeps its C header next to its Clang module map, named after the Swift module. Every other bundle keeps it at the root.
def native_header(bundle: Path) -> Path:
    swift = sorted((bundle / "native-abi").glob("*.h"))
    return swift[0] if swift else bundle / "demo.h"


def project(root: Path, source: str = SOURCE, name: str = "demo") -> Path:
    root.mkdir(exist_ok=True)
    config = root / "module.yaml"
    config.write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return config


def test_native_bindings_emit_same_c_abi_for_both_targets_and_are_reproducible(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input"))
    left = tmp_path / "c"
    right = tmp_path / "cpp"

    assert compiler.generate("c", left) == ("demo.h", "polyglue-abi.json", "polyglue-integration.cmake")
    assert compiler.generate("cpp", right) == ("demo.h", "polyglue-abi.json", "demo.hpp", "polyglue-integration.cmake")

    header = (left / "demo.h").read_bytes()
    assert header == (right / "demo.h").read_bytes()
    assert b"uint64_t accountId;" in header
    assert header.index(b"struct demo_inner") < header.index(b"struct demo_outer")
    assert b"demo_outer arg1, int16_t arg2" in header

    cpp = (right / "demo.hpp").read_bytes()
    assert b"uint64_t accountId;" in cpp
    assert b"virtual Outer load(Outer input, int16_t count)" in cpp
    assert b"virtual void reset()" in cpp

    manifest = json.loads((right / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert manifest["files"]["demo.h"] == sha256(header).hexdigest()
    assert manifest["files"]["demo.hpp"] == sha256(cpp).hexdigest()
    assert manifest["files"]["support/CMakeLists.txt"] == sha256((right / "support/CMakeLists.txt").read_bytes()).hexdigest()
    assert manifest["module"] == ["demo"]
    assert manifest["target"] == "cpp"

    counterpart = Compiler.from_file(project(tmp_path / "relocated"))
    other = tmp_path / "other"
    counterpart.generate("cpp", other)

    def snapshot(bundle: Path):
        return {path.relative_to(bundle): path.read_bytes() for path in bundle.rglob("*") if path.is_file()}

    assert snapshot(right) == snapshot(other)


def test_cpp_namespace_override_keeps_the_c_contract_and_other_target_defaults(tmp_path):
    config = project(tmp_path / "input")
    original = config.read_text(encoding="utf-8")
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", tmp_path / "original")
    config.write_text(original + "targets: {cpp: {namespace: app::std}}\n", encoding="utf-8")
    custom = tmp_path / "custom"
    plan = compiler.validate("cpp")
    compiler.generate("cpp", custom)

    assert plan.module == ("demo",) and plan.namespace == "app::std"
    assert (custom / "demo.h").read_bytes() == (tmp_path / "original/demo.h").read_bytes()
    header = (custom / "demo.hpp").read_text(encoding="utf-8")
    assert "namespace app::std {" in header
    assert "::app::std::Outer" in header
    assert "::std::unique_ptr" in header

    assert "kotlin/demo/Store.kt" in compiler.generate("kotlin", tmp_path / "kotlin")


def test_c_async_operation_identity_and_target_selection(tmp_path):
    source = "record Value { count: int32; } interface Store { async load(input: Value): Value; async reset(): void; loadCount(): int32; }"
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("c")
    load, reset, load_count = plan.interfaces[0].operations
    assert len({load.async_contract, reset.async_contract, load_count.async_contract}) == 3
    assert load_count.async_contract is None
    output = tmp_path / "generated"
    compiler.generate("c", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    assert "demo_store_load_take(polyglue_token operation, demo_value *result, polyglue_error_details **details)" in header
    assert "demo_store_load_fail_details(polyglue_token completion, polyglue_error_details *details)" in header
    assert "polyglue_error_details_copy((const polyglue_error_details *)delivery.data, details);" in header
    assert "demo_store_load_observing(polyglue_token context, polyglue_token owner, polyglue_token cancellation, demo_value arg1, polyglue_token *operation)" in header
    assert "demo_store_reset_complete(polyglue_token completion)" in header
    assert "demo_store_load_count(polyglue_token owner, int32_t *result, polyglue_error_details **details)" in header
    assert "demo_store_reset_destroy" not in header
    cpp_output = tmp_path / "generated-cpp"
    compiler.generate("cpp", cpp_output)
    assert (cpp_output / "demo.h").read_text(encoding="utf-8") == header
    cpp_header = (cpp_output / "demo.hpp").read_text(encoding="utf-8")
    assert "::polyglue::Future<::demo::Value> load(::demo::Value input)" in cpp_header
    assert "virtual void load(::demo::Value input, ::polyglue::Completion<::demo::Value>)" in cpp_header
    assert "::polyglue::detail::AsyncAbi::start<::demo::Value>(start, take)" in cpp_header and "connect(" not in cpp_header


def test_nominal_members_are_emitted_and_part_of_the_contract(tmp_path):
    shapes = "flags Rights { None = 0, Read = 1, High = 2147483648, All = 2147483649 } record Input { state: State; rights: Rights; } interface Store { async save(input: Input): Rights; load(): State; }"
    source = f"enum State {{ Default = -2147483648, Open = 32 }} {shapes}"
    compiler = Compiler.from_file(project(tmp_path, source))
    left = compiler.validate("c")
    assert [enum.known_mask for enum in left.enums] == [2147483649, 0]

    reordered = source.replace("Default = -2147483648, Open = 32", "Open = 32, Default = -2147483648")
    reordered_plan = Compiler.from_file(project(tmp_path / "reordered", reordered)).validate("cpp")
    assert left.interfaces[0].contract == reordered_plan.interfaces[0].contract

    changed = source.replace("Open = 32", "Open = 33")
    changed_plan = Compiler.from_file(project(tmp_path / "changed", changed)).validate("cpp")
    assert left.interfaces[0].contract != changed_plan.interfaces[0].contract
    assert left.interfaces[0].operations[0].async_contract != changed_plan.interfaces[0].operations[0].async_contract

    destination = tmp_path / "generated"
    compiler.generate("cpp", destination)
    header = (destination / "demo.h").read_text(encoding="utf-8")
    assert "typedef int32_t demo_state;" in header
    assert "typedef uint32_t demo_rights;" in header
    assert "DEMO_STATE_DEFAULT ((demo_state)-2147483648LL)" in header
    cpp = (destination / "demo.hpp").read_text(encoding="utf-8")
    assert "enum class State : int32_t" in cpp
    assert "fromBits(uint32_t bits)" in cpp


def test_cli_validates_without_writing_and_generates_native_headers(tmp_path, capsys):
    config = project(tmp_path)
    destination = tmp_path / "generated"
    initial = set(tmp_path.iterdir())
    arguments = ["--config", str(config), "--target", "c", "--json"]

    assert main(["validate", *arguments]) == 0
    assert json.loads(capsys.readouterr().out) == {"modules": [{"module": "demo", "targets": ["c"]}]}
    assert set(tmp_path.iterdir()) == initial
    assert main(["generate", *arguments, "--output", str(destination)]) == 0
    assert json.loads(capsys.readouterr().out) == {"outputs": [{"module": "demo", "target": "c", "output": str(destination), "files": ["demo.h", "polyglue-abi.json", "polyglue-integration.cmake"]}]}


def test_cli_generates_every_declared_target_into_its_configured_output(tmp_path, capsys):
    config = project(tmp_path)
    no_targets = ["--config", str(config)]

    assert main(["validate", *no_targets]) == 1
    assert "TARGET_REQUIRED: Choose --target or declare targets" in capsys.readouterr().err

    config.write_text("module: {name: demo}\nsources: [main.idl]\ntargets:\n  c: {prefix: app_demo, output: build/native/c}\n  cpp: {}\n", encoding="utf-8")

    assert main(["validate", *no_targets]) == 0
    assert capsys.readouterr().out == "Validated c, cpp bindings for demo.\n"
    assert main(["generate", *no_targets, "--output", str(tmp_path / "out")]) == 1
    assert "Choose --target when --output is used" in capsys.readouterr().err
    assert main(["generate", *no_targets]) == 0
    assert capsys.readouterr().out == f"Generated 3 c files for demo in {tmp_path / 'build/native/c'}.\nGenerated 4 cpp files for demo in {tmp_path / 'generated/cpp'}.\n"
    assert "struct app_demo_outer" in (tmp_path / "build/native/c/demo.h").read_text(encoding="utf-8")
    assert (tmp_path / "generated/cpp/demo.hpp").is_file()

    (tmp_path / "elsewhere").mkdir()
    (tmp_path / "build/native").rename(tmp_path / "moved")
    (tmp_path / "build/native").symlink_to(tmp_path / "elsewhere")
    assert main(["generate", *no_targets, "--target", "c"]) == 1
    assert "OUTPUT_PATH: Configured output path component is not a plain directory" in capsys.readouterr().err
    assert not any((tmp_path / "elsewhere").iterdir())


@pytest.mark.parametrize(
    ("declarations", "code"),
    [
        ("", "NATIVE_EMPTY"),
        ("private record Hidden { id: int32; }", "NATIVE_UNSUPPORTED"),
        ("private const Sizes: list<list<int32>> = [[1]];", "NATIVE_UNSUPPORTED"),
        ("record Empty {}", "NATIVE_UNSUPPORTED"),
        ("record Value { data: bytes = []; }", "NATIVE_UNSUPPORTED"),
        ("@other record Value { id: int32; }", "ANNOTATION_UNKNOWN"),
        ("interface Service { load(tokens: list<CancellationToken>): void; }", "NATIVE_UNSUPPORTED"),
        ("async callback Done(): void; interface Service { run(done: Done): void; }", "NATIVE_UNSUPPORTED"),
        ("callback Ping(pong: Pong): void; callback Pong(ping: Ping): void; interface Service { run(ping: Ping): void; }", "NATIVE_UNSUPPORTED"),
        ('callback Done(): void; interface Service { run(@ownership("borrowed") done: Done): void; }', "ANNOTATION_ARGUMENTS"),
        ("callback Done(): void; interface Service { run(@ownership(1) done: Done): void; }", "ANNOTATION_ARGUMENTS"),
        ('callback Done(): void; interface Service { run(@thread("main") done: Done): void; }', "ANNOTATION_PLACEMENT"),
        ('callback Done(): void; interface Service { run(@ownership("retained") @ownership("retained") done: Done): void; }', "ANNOTATION_DUPLICATE"),
        ('interface Service { run(@ownership("retained") count: int32): void; }', "NATIVE_UNSUPPORTED"),
        ("interface Service { static load(): int32; loadData(): int32; }", "STATIC_WITHOUT_NATIVE"),
        ("interface Service +ruby { loadData(): int32; }", "UNKNOWN_IMPLEMENTATION"),
        ("interface Service +cpp +kotlin +cpp { loadData(): int32; }", "DUPLICATE_IMPLEMENTATION"),
        ("record ServiceStatics { id: int32; } interface Service +cpp { static load(): int32; loadData(): int32; }", "NATIVE_NAME_COLLISION"),
        ("record Value { new: int32; }", "NATIVE_NAME"),
        ("record Value { _2: int32; }", "NATIVE_NAME"),
        ("record FooBar { id: int32; } record Foo_Bar { id: int32; }", "NATIVE_NAME_COLLISION"),
        ("enum State { NotReady = 0, not_ready = 1 }", "NATIVE_NAME_COLLISION"),
        ("flags Rights { Rights = 1 }", "NATIVE_NAME_COLLISION"),
        ("record Value { item1: int32; item_1: int32; }", "NATIVE_NAME_COLLISION"),
        ("interface Builder { bind(): int32; }", "NATIVE_NAME_COLLISION"),
        ("interface FirstFoo { bar(): int32; } interface First { fooBar(): int32; }", "NATIVE_NAME_COLLISION"),
    ],
)
def test_rejects_unlowerable_semantics_before_creating_artifacts(tmp_path, declarations, code):
    compiler = Compiler.from_file(project(tmp_path, declarations))
    root = tmp_path / "generated"

    with pytest.raises(SemanticError) as raised:
        compiler.generate("c", root)

    assert raised.value.code == code
    assert not root.exists()


def test_scalar_record_defaults_are_applied_only_by_supported_host_constructors(tmp_path):
    source = r"""
private const Greeting: string = "\u0000💡\"$";
private const Alias: string = Greeting;
enum Mode { Ready = 4 }
flags Rights { High = 2147483648 }
record Settings {
    label: optional<string> = Alias;
    enabled: bool = false;
    debug_enabled: optional<bool> = true;
    priority: optional<int8> = 1;
    signed_min: int64 = -9223372036854775808;
    signed_positive: int64 = 42;
    maximum: uint64 = 18446744073709551615;
    small: int8 = -128;
    short_value: int16 = -32768;
    byte_value: uint8 = 255;
    unsigned_short: uint16 = 65535;
    unsigned_int: uint32 = 4294967295;
    negative_zero: float32 = -0.0;
    tiny: float64 = 5e-324;
    mode: Mode = Mode.Ready;
    rights: optional<Rights> = Rights.High;
    absent: optional<int32> = null;
    attachment: optional<bytes> = null;
    account: int32;
}
interface Store { load(input: Settings): Settings; }
"""
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    compiler.generate("c", tmp_path / "c")
    baseline = (tmp_path / "c/demo.h").read_bytes()

    for target in ("cpp", "dart", "objc", "swift", "kotlin", "wasm"):
        compiler.generate(target, tmp_path / target)
        assert native_header(tmp_path / target).read_bytes() == baseline

    cpp = (tmp_path / "cpp/demo.hpp").read_text(encoding="utf-8")
    assert 'initialLabel = ::std::string("\\x00\\xf0\\x9f\\x92\\xa1\\x22\\x24", 7)' in cpp
    assert "initialSignedMin = INT64_MIN" in cpp
    assert "initialMaximum = UINT64_C(18446744073709551615)" in cpp
    assert "initialNegativeZero = -0x0.0p+0f" in cpp
    assert "initialAttachment = ::std::nullopt" in cpp

    swift = (tmp_path / "swift/demo.swift").read_text(encoding="utf-8")
    assert r'Swift.String? = "\u{0}\u{1f4a1}\u{22}\u{24}"' in swift
    assert "Swift.Float(bitPattern: 2147483648)" in swift
    assert "Swift.Double(bitPattern: 1)" in swift
    assert "Mode = Mode.ready" in swift
    assert "Swift.Int32)" in swift

    kotlin = (tmp_path / "kotlin/kotlin/demo/Settings.kt").read_text(encoding="utf-8")
    assert r'kotlin.String? = "\u0000\ud83d\udca1\u0022\u0024"' in kotlin
    assert "kotlin.Long.MIN_VALUE" in kotlin
    assert "kotlin.Boolean = false," in kotlin
    assert "kotlin.Float.fromBits(0x80000000u.toInt())" in kotlin
    assert "kotlin.Double.fromBits(0x0000000000000001uL.toLong())" in kotlin
    assert "Rights? = Rights." in kotlin
    assert "val `account`: kotlin.Int," in kotlin

    wasm = (tmp_path / "wasm/demo.mjs").read_text(encoding="utf-8")
    assert r'options.label : "\u0000\ud83d\udca1\"$"' in wasm
    assert "options.maximum : 18446744073709551615n" in wasm
    assert "options.negativeZero : -0.0" in wasm
    assert "options.tiny : 5e-324" in wasm
    assert "options.mode : 4" in wasm
    assert "options.rights : 2147483648" in wasm

    dart = (tmp_path / "dart/dart/lib/src/demo_settings.dart").read_text(encoding="utf-8")
    assert r'String? label = "\u0000\ud83d\udca1\"\$"' in dart
    assert "FieldValue<BigInt> maximum = _polyglueFields.omittedFieldValue" in dart
    assert "BigInt.parse('18446744073709551615')" in dart
    assert "double negativeZero = -0.0" in dart
    assert "this.mode = Mode.Ready" in dart
    assert "Rights? rights = Rights.High" in dart
    assert "Uint8List? attachment = null" in dart
    assert "show FieldValue" in (tmp_path / "dart/dart/lib/demo.dart").read_text(encoding="utf-8")

    objc = (tmp_path / "objc/objc/demo-settings.mm").read_text(encoding="utf-8")
    assert 'initWithBytes:"\\x00\\xf0\\x9f\\x92\\xa1\\x22\\x24" length:7' in objc
    assert "options.enabled = NO;" in objc
    assert "options.debugEnabled = @(YES);" in objc
    assert "options.maximum = UINT64_C(18446744073709551615);" in objc
    assert "options.negativeZero = -0x0.0p+0f;" in objc
    assert "options.mode = static_cast<DemoMode>(4);" in objc
    assert "options.rights = @(2147483648);" in objc
    assert "options.attachment = nil;" in objc


def test_scalar_arrays_lower_to_the_same_c_abi_with_cpp_defaults(tmp_path):
    source = """
private const Samples: array<float32> = [-0.0, 1.5];
record Value {
    samples: array<float32> = Samples;
    enabled: array<bool> = [true, false];
    exact: optional<array<uint64>> = null;
    maximum: array<uint64> = [18446744073709551615];
    empty: array<int32> = [];
}
interface Store {
    read(value: Value): Result<array<int64>, optional<array<float64>>>;
    async convert(input: array<float64>): array<uint16>;
}
"""
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")
    compiler.generate("swift", tmp_path / "swift")
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("dart", tmp_path / "dart")
    header = (tmp_path / "cpp/demo.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "cpp/demo.hpp").read_text(encoding="utf-8")
    swift = (tmp_path / "swift/demo.swift").read_text(encoding="utf-8")
    kotlin = tmp_path / "kotlin/kotlin/demo"

    assert header == (tmp_path / "c/demo.h").read_text(encoding="utf-8")
    assert header == native_header(tmp_path / "swift").read_text(encoding="utf-8")
    assert header == (tmp_path / "kotlin/demo.h").read_text(encoding="utf-8")
    assert header == (tmp_path / "dart/demo.h").read_text(encoding="utf-8")
    assert "typedef struct demo_array_float64 {\n    const double *data;" in header
    assert "typedef struct demo_array_uint16 {\n    const uint16_t *data;" in header
    assert "polyglue_array_capture(POLYGLUE_SCALAR_F64" in header
    assert "polyglue_array_copy(scope, POLYGLUE_SCALAR_BOOL" in header
    assert "::std::vector<float>{-0x0.0p+0f, 0x1.8000000000000p+0f}" in cpp
    assert "::polyglue::BoolArray{true, false}" in cpp
    assert "::std::vector<int32_t>{}" in cpp
    assert "initialExact = ::std::nullopt" in cpp
    assert "::polyglue::detail::ScalarArray::copy<double>" in cpp
    assert "Swift.ContiguousArray<Swift.Float>([Swift.Float(bitPattern: 2147483648), Swift.Float(bitPattern: 1069547520)])" in swift
    assert "Swift.ContiguousArray<Swift.Bool>([true, false])" in swift
    assert "Swift.ContiguousArray<Swift.Int32>([])" in swift
    assert "PolyGlueSupport.Arrays.read(owner, kind: POLYGLUE_SCALAR_F64)" in swift
    model = (kotlin / "Value.kt").read_text(encoding="utf-8")
    assert "@file:kotlin.OptIn(kotlin.ExperimentalUnsignedTypes::class)" in model
    assert "samples`: kotlin.FloatArray = kotlin.floatArrayOf(kotlin.Float.fromBits(0x80000000u.toInt())" in model
    assert "kotlin.booleanArrayOf(true, false)" in model
    assert "kotlin.intArrayOf()" in model
    assert "kotlin.ULongArray? = null" in model
    assert "get() = polyglueBytes3?.copyOf()" in model
    codecs = (kotlin / "_polyglue-arrays.kt").read_text(encoding="utf-8")
    assert "buffer.asShortBuffer().put(value.asShortArray())" in codecs
    assert "return result.asULongArray()" in codecs
    assert "return kotlin.BooleanArray(buffer.remaining())" in codecs
    api = (kotlin / "Store.kt").read_text(encoding="utf-8")
    assert "suspend fun `convert`(`input`: kotlin.DoubleArray): kotlin.UShortArray" in api
    bridge = (tmp_path / "kotlin/demo-kotlin.cpp").read_text(encoding="utf-8")
    assert "readScalarArray<double>" in bridge
    assert "writeScalarArray<uint16_t>" in bridge

    dart = tmp_path / "dart/dart/lib/src"
    model = (dart / "demo_value.dart").read_text(encoding="utf-8")
    assert "Float32List.fromList([-0.0, 1.5])" in model
    assert "List<bool>.of([true, false])" in model
    assert "List<BigInt>.of([BigInt.parse('18446744073709551615')])" in model
    assert "sameResultValue(samples, other.samples)" in model
    assert "_polyglueArray.uint64Array.snapshot(_polyglueValue)" in model
    interface = (dart / "demo_store.dart").read_text(encoding="utf-8")
    assert "Result<List<BigInt>, Float64List?> read(Value value);" in interface
    assert "Future<Uint16List> convert(Float64List input);" in interface
    dart_bridge = (tmp_path / "dart/demo-dart.cpp").read_text(encoding="utf-8")
    assert "references->copyArray<double>" in dart_bridge


def test_lists_share_a_c_contract_and_preserve_cpp_ownership(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")
    c = (tmp_path / "c/lists.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "cpp/lists.hpp").read_text(encoding="utf-8")

    assert c == (tmp_path / "cpp/lists.h").read_text(encoding="utf-8")
    assert "typedef struct lists_list_string" in c
    assert "typedef struct lists_list_bytes" in c
    assert "polyglue_list_measure(POLYGLUE_LIST_UTF8," in c
    assert "polyglue_list_capture(polyglue_private_view_lists_list_string" in c
    assert "polyglue_list_copy(scope, POLYGLUE_LIST_BYTES," in c
    assert "polyglue_array_measure(POLYGLUE_LIST_BOOL," in c
    assert "polyglue_array_copy(scope, POLYGLUE_LIST_U64," in c
    assert "typedef struct lists_list_float32" in c
    assert "typedef struct lists_array_float32" in c
    assert "virtual ::std::vector<::std::string> names(::std::vector<::std::string> input)" in cpp
    assert "::std::vector<::std::string>{::std::string" in cpp
    assert "::polyglue::detail::ListValue::copy<::std::vector<::std::uint8_t>>" in cpp
    assert "::polyglue::detail::ScalarArray::copy<bool, true>" in cpp
    assert "::std::vector<bool> choices;" in cpp
    assert "Conversion<lists_optional_array_float32>::toNative" in cpp
    assert "Conversion<lists_optional_list_float32>::toNative" in cpp
    assert "Conversion<lists_batch>::toNative((*value), listValues)" in cpp

    swift_output = tmp_path / "swift"
    compiler.generate("swift", swift_output)

    assert c == native_header(swift_output).read_text(encoding="utf-8")
    swift = (swift_output / "lists.swift").read_text(encoding="utf-8")
    assert "Swift.Array<Swift.String>" in swift
    assert "Swift.Array<Foundation.Data>?" in swift
    assert "PolyGlueSupport.Lists.copy(polyglue_private_view_lists_list_string(value), kind: POLYGLUE_LIST_UTF8" in swift
    assert "PolyGlueSupport.Lists.read(owner, kind: POLYGLUE_LIST_BYTES)" in swift
    assert "let status = try PolyGlueSupport.Values.withView(polyglueArg1)" in swift
    assert "try polyglueWithNative(polyglueArg2)" in swift


def test_scalar_only_lists_preserve_boolean_capture_and_foundation_boxing(tmp_path):
    source = "interface Probe { bits(input: list<bool>): list<bool>; }"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    output = tmp_path / "cpp"
    compiler.generate("cpp", output)

    assert "#include <polyglue/list-value.hpp>" in (output / "demo.hpp").read_text(encoding="utf-8")

    objc = tmp_path / "objc"
    compiler.generate("objc", objc)
    assert (objc / "demo.h").read_bytes() == (output / "demo.h").read_bytes()
    header = (objc / "objc/demo-probe.h").read_text(encoding="utf-8")
    assert "NSArray<NSNumber *> *)bits:(NSArray<NSNumber *> *)" in header
    assert not (objc / "objc/demo-list-bool.h").exists()


def test_native_nominal_lists_check_elements_and_specialize_the_contract(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/nominal"
    compiler = Compiler.from_file(fixture / "module.yaml")
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")

    native = (tmp_path / "c/nominal-lists.h").read_text(encoding="utf-8")
    assert native == (tmp_path / "cpp/nominal-lists.h").read_text(encoding="utf-8")
    assert "const nominal_lists_availability *data;" in native
    assert "polyglue_private_valid_nominal_lists_sharing(value.data[index])" in native
    cpp = (tmp_path / "cpp/nominal-lists.hpp").read_text(encoding="utf-8")
    assert "::std::vector<Availability> availabilities;" in cpp
    assert "::std::optional<::std::vector<Sharing>> grants;" in cpp
    assert "::std::vector<Availability>{static_cast<Availability>(-7), static_cast<Availability>(5), static_cast<Availability>(-7)}" in cpp
    assert "listValues.viewNominal<nominal_lists_sharing>" in cpp

    source = "enum Availability { Ready = 7 } interface Service { run(input: list<Availability>): list<Availability>; }"
    previous = Compiler.from_file(project(tmp_path / "previous", source)).validate("c")
    updated = Compiler.from_file(project(tmp_path / "updated", source.replace("Ready = 7", "Ready = 8"))).validate("c")
    assert previous.interfaces[0].contract != updated.interfaces[0].contract

    record_source = "record Entry { count: int32; } interface Service { run(input: list<Entry>): list<Entry>; }"
    Compiler.from_file(project(tmp_path / "record", record_source)).validate("wasm")

    set_source = "private const Numbers: set<int32> = [1]; interface Service { run(): void; }"
    with pytest.raises(SemanticError, match="Expected a public record, variant, interface, callback, enum or flags declaration"):
        Compiler.from_file(project(tmp_path / "set", set_source)).validate("c")


def test_objc_value_lists_use_foundation_types_and_scoped_native_storage(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/apple/objc/optional/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "objc"
    compiler.generate("objc", output)

    assert (output / "objc-options.h").read_bytes() == (tmp_path / "cpp/objc-options.h").read_bytes()
    sources = output / "objc"
    header = (sources / "objc-options-batch.h").read_text(encoding="utf-8")
    assert "NSArray<NSString *> *names" in header
    assert "NSArray<NSData *> *blobs" in header
    model = (sources / "objc-options-batch.mm").read_text(encoding="utf-8")
    assert "snapshotList<NSData, polyglue::ObjcValues::bytes>" in model
    assert "options.names = @[" in model
    internal = (sources / "records-private.h").read_text(encoding="utf-8")
    assert "decodeList<NSString, polyglue::ObjcValues::text>" in internal
    assert "capture.captureList<NSData>(value)" in internal
    numeric = (sources / "objc-options-numeric-lists.mm").read_text(encoding="utf-8")
    assert "options.switches = @[@YES, @NO, @YES];" in numeric
    assert "polyglue::ObjcScalarLists::equalFloats<float>" in numeric
    assert "polyglue::ObjcScalarLists::hashFloats<double>" in numeric
    assert "read<uint64_t, false>(owner, ::polyglue::abi::listU64)" in internal


def test_kotlin_lists_use_collection_types_and_jni_byte_transport(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-arrays/kotlin.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "kotlin"
    compiler.generate("kotlin", output)

    assert (output / "arrays.h").read_bytes() == (tmp_path / "cpp/arrays.h").read_bytes()
    package = output / "kotlin/arrays"
    model = (package / "Series.kt").read_text(encoding="utf-8")
    assert "`exact`: kotlin.collections.List<kotlin.ULong> = kotlin.collections.listOf(18446744073709551615uL" in model
    assert "`floats`?.let { java.util.Collections.unmodifiableList(java.util.ArrayList(it)) }" in model
    assert "kotlin.collections.listOf(" in model
    assert "?.let { polyglue.support.copyListValues(it) }" in model
    api = (package / "ListStore.kt").read_text(encoding="utf-8")
    assert "`readings`: kotlin.collections.List<kotlin.Double>" in api
    assert "`input`: kotlin.collections.List<kotlin.String>" in api
    codecs = (package / "_polyglue-arrays.kt").read_text(encoding="utf-8")
    assert "buffer.putLong(item.toLong())" in codecs
    assert "buffer.getLong().toULong()" in codecs
    bridge = (output / "arrays-kotlin.cpp").read_text(encoding="utf-8")
    assert "readScalarArray<uint64_t>(offset + 1, ::polyglue::abi::listU64" in bridge
    assert "writeScalarArray<double>(0, ::polyglue::abi::listF64" in bridge
    assert "references.readList(offset + 1, ::polyglue::abi::listBytes" in bridge
    assert "outputValues.writeList(0, ::polyglue::abi::listUtf8" in bridge


def test_wasm_lists_keep_their_public_type_and_share_native_transport(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/wasm/optional/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "wasm"
    compiler.generate("wasm", output)

    assert (output / "web-preferences.h").read_bytes() == (tmp_path / "cpp/web-preferences.h").read_bytes()
    types = (output / "web-preferences.d.mts").read_text(encoding="utf-8")
    assert "sequence(input: globalThis.ReadonlyArray<bigint>): globalThis.ReadonlyArray<bigint>;" in types
    assert "wide(input: globalThis.BigUint64Array): globalThis.BigUint64Array;" in types
    assert "readonly rates: globalThis.ReadonlyArray<number> | null;" in types
    assert "texts(input: globalThis.ReadonlyArray<string>): globalThis.ReadonlyArray<string>;" in types
    assert "readonly blobs: globalThis.ReadonlyArray<globalThis.Uint8Array> | null;" in types
    js = (output / "web-preferences.mjs").read_text(encoding="utf-8")
    assert "options.decisions : [true, false, true]" in js
    assert "options.digits : [18446744073709551615n, 9007199254740993n]" in js
    assert "return this.#rates === null ? null : this.#rates.slice();" in js
    assert "return this.#blobs === null ? null : this.#blobs.map((item) => new globalThis.Uint8Array(item));" in js
    assert "inputValues.writeValueList(0, polyglueArg1, true, PolyGlueStatus.InvalidArgument)" in js
    assert "outputValues.readValueList(0, false)" in js
    assert 'inputValues.writeScalarList(0, polyglueArg1, "BigUint64Array", (item) => requireInteger(item, 64, false), PolyGlueStatus.InvalidArgument)' in js
    bridge = (output / "web-preferences-wasm.cpp").read_text(encoding="utf-8")
    assert "inputValues->array<uint64_t>(0, ::polyglue::abi::listU64, view)" in bridge
    assert "outputValues->copyArray<uint64_t>(0, ::polyglue::abi::listU64, value)" in bridge
    assert "lists.read(0, ::polyglue::abi::listUtf8, view)" in bridge
    assert "outputValues->copyList(0, ::polyglue::abi::listBytes, value)" in bridge


def test_dart_lists_use_native_types_in_records_calls_and_results(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-arrays/dart.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "dart"
    compiler.generate("dart", output)

    assert (output / "arrays.h").read_bytes() == (tmp_path / "cpp/arrays.h").read_bytes()
    sources = output / "dart/lib/src"
    model = (sources / "arrays_list_recording.dart").read_text(encoding="utf-8")
    assert 'static final List<String> _polyglueDefaultNames = ["first", "", "first"];' in model
    assert "final List<Uint8List>? blobs;" in model
    assert "_polyglueArray.uint64List.snapshot(_polyglueValue)" in model
    assert "_polyglueList.byteList.snapshot(blobs)" in model
    api = (sources / "arrays_list_store.dart").read_text(encoding="utf-8")
    assert "List<int> numbers(List<int> input);" in api
    assert "Future<Result<ListRecording, List<Uint8List>>> transfer(String label, ListRecording? input);" in api
    source = (output / "arrays-dart.cpp").read_text(encoding="utf-8")
    assert "polyglue::detail::ListViews lists(inputValues);" in source
    assert "references->packList(offset + 1, ::polyglue::abi::listBytes, " in source
    assert "outputValues->copyArray<uint8_t>(0, ::polyglue::abi::listU8, value)" in source


def test_swift_scalar_lists_use_native_arrays_and_preserve_distinct_scalar_kinds(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/scalar-lists.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("c", tmp_path / "c")
    output = tmp_path / "swift"
    compiler.generate("swift", output)

    assert native_header(output).read_bytes() == (tmp_path / "c/scalar-lists.h").read_bytes()
    swift = (output / "scalar-lists.swift").read_text(encoding="utf-8")
    assert "Swift.Array<Swift.UInt64>([18446744073709551615, 9007199254740993])" in swift
    assert "Swift.Array<Swift.Bool>([true, false, true])" in swift
    assert "public let readings: Swift.Array<Swift.Float>?" in swift
    assert "public let reference: Swift.ContiguousArray<Swift.Float>?" in swift
    assert "PolyGlueSupport.Arrays.copyList(polyglue_private_view_scalar_lists_list_float32(value), kind: POLYGLUE_LIST_F32" in swift
    assert "PolyGlueSupport.Arrays.booleanList(polyglue_private_view_scalar_lists_list_bool(value))" in swift
    assert "PolyGlueSupport.Arrays.read(owner, kind: POLYGLUE_LIST_BOOL)" in swift


@pytest.mark.parametrize("method", ["read(): bytes", "write(item: Outer): void"])
def test_async_value_generation_captures_arguments_and_materializes_results(tmp_path, method):
    source = f"record Outer {{ item: Inner; }} record Inner {{ text: string; }} interface Service {{ async {method}; }}"

    compiler = Compiler.from_file(project(tmp_path, source))
    compiler.generate("cpp", tmp_path / "generated")
    header = (tmp_path / "generated" / "demo.h").read_text(encoding="utf-8")

    if method.startswith("read"):
        assert "_take(polyglue_token operation, polyglue_token *result, polyglue_error_details **details)" in header
    else:
        assert "polyglue_private_capture_demo_outer(arg1, &cursor)" in header


def test_rejects_wrong_targets_empty_selection_and_ambiguous_module_choice(tmp_path):
    first = tmp_path / "first"
    config = project(first)
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("flutter")
    assert raised.value.code == "TARGET_UNSUPPORTED"

    (first / "main.idl").unlink()
    config.write_text("module: {name: demo}", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("cpp")
    assert raised.value.code == "NATIVE_EMPTY"

    project(first)
    project(tmp_path / "second", "record Item { id: int32; }", "other")
    config = tmp_path / "polyglue.yaml"
    config.write_text("modules: [first/module.yaml, second/module.yaml]", encoding="utf-8")
    compiler = Compiler.from_file(config)
    assert compiler.modules() == (("demo",), ("other",))
    with pytest.raises(SemanticError) as raised:
        compiler.validate("cpp")
    assert raised.value.code == "MODULE_REQUIRED"
    with pytest.raises(SemanticError) as raised:
        compiler.validate("cpp", ("missing",))
    assert raised.value.code == "UNKNOWN_MODULE"
    assert compiler.validate("cpp", ("other",)).module == ("other",)


def layered_project(root: Path, repository: str, domain_prefix: str = "dom") -> Path:
    root.mkdir()
    project(root / "domain", "record User { id: uint64; } enum Role { Admin = 1 } interface Clock { now(): int64; }", "domain")
    (root / "domain" / "module.yaml").write_text(f"module: {{name: domain}}\nsources: [main.idl]\ntargets: {{c: {{prefix: {domain_prefix}}}, cpp: {{}}}}\n", encoding="utf-8")
    project(root / "repository", repository, "repository")
    (root / "repository" / "module.yaml").write_text("module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets: {c: {}, cpp: {}}\n", encoding="utf-8")
    config = root / "polyglue.yaml"
    config.write_text("modules: [repository/module.yaml]", encoding="utf-8")
    return config


def test_dependency_references_keep_the_defining_module_identity(tmp_path):
    repository = "import domain.User; import domain.Role; import domain.Clock; record Account { owner: User; role: optional<Role>; } interface Users { find(id: uint64): User; roles(): list<Role>; clock(): Clock; }"
    config = layered_project(tmp_path / "first", repository)
    analysis, manifests, selected = load_source_config(config)
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    span = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)

    plan = lower_native(analysis, span, "cpp", ("repository",), c_prefixes)
    assert selected == (("domain",), ("repository",))
    assert [(item.module, item.prefix, [(native_type.identity[-1], native_type.c_name) for native_type in item.types]) for item in plan.imports] == [(("domain",), "dom", [("Clock", "polyglue_token"), ("Role", "dom_role"), ("User", "dom_user")])]
    assert plan.imports[0].types[0].interface == "dom_clock"
    assert [record.type.c_name for record in plan.records] == ["repository_account"]
    assert not lower_native(analysis, span, "cpp", ("domain",), c_prefixes).imports

    renamed = layered_project(tmp_path / "renamed", repository, "identity")
    analysis, manifests, _ = load_source_config(renamed)
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    renamed_plan = lower_native(analysis, span, "cpp", ("repository",), c_prefixes)
    assert [native_type.c_name for native_type in renamed_plan.imports[0].types] == ["polyglue_token", "identity_role", "identity_user"]
    assert renamed_plan.interfaces[0].contract == plan.interfaces[0].contract

    compiler = Compiler.from_file(config)
    plain = Compiler.from_file(layered_project(tmp_path / "plain", "import domain.User; interface Users { find(id: uint64): User; }"))
    with pytest.raises(SemanticError, match="Set targets.dart.include_prefix in module domain") as raised:
        plain.validate("dart", ("repository",))
    assert raised.value.code == "NATIVE_IMPORT"
    with pytest.raises(SemanticError, match="Set targets.kotlin.include_prefix in module domain") as raised:
        plain.validate("kotlin", ("repository",))
    assert raised.value.code == "NATIVE_IMPORT"
    with pytest.raises(SemanticError, match="Set targets.c.include_prefix in module domain") as raised:
        compiler.validate("c", ("repository",))
    assert raised.value.code == "NATIVE_IMPORT"
    assert compiler.validate("c", ("domain",)).module == ("domain",)


def test_project_generates_every_module_like_separate_generation(tmp_path, capsys):
    repository = "record Account { id: uint64; } interface Accounts { count(): int32; }"
    together = layered_project(tmp_path / "together", repository)
    separate = layered_project(tmp_path / "separate", repository).parent

    assert main(["generate", "--config", str(together)]) == 0
    output = capsys.readouterr().out.splitlines()
    assert output[0] == f"Generated 3 c files for domain in {tmp_path / 'together/domain/generated/c'}."
    assert len(output) == 4
    assert main(["generate", "--config", str(together), "--target", "c", "--output", str(tmp_path / "out")]) == 1
    assert "MODULE_REQUIRED: Choose --module or use a module YAML when --output is used" in capsys.readouterr().err
    assert main(["generate", "--config", str(together), "--module", "repository", "--target", "c", "--output", str(tmp_path / "out")]) == 0
    assert capsys.readouterr().out == f"Generated 3 c files for repository in {tmp_path / 'out'}.\n"
    assert main(["validate", "--config", str(together), "--module", "domain"]) == 0
    assert "repository" not in capsys.readouterr().out

    for module in ("domain", "repository"):
        assert main(["generate", "--config", str(separate / module / "module.yaml")]) == 0

    for module in ("domain", "repository"):
        for target in ("c", "cpp"):
            left = tmp_path / "together" / module / "generated" / target
            right = separate / module / "generated" / target
            names = sorted(path.relative_to(left).as_posix() for path in left.rglob("*") if path.is_file())
            assert names == sorted(path.relative_to(right).as_posix() for path in right.rglob("*") if path.is_file())
            assert all((left / name).read_bytes() == (right / name).read_bytes() for name in names)


@pytest.mark.parametrize("module", ["std", "class"])
def test_reserved_cpp_namespace_requires_an_override_without_changing_the_idl(tmp_path, module):
    config = project(tmp_path, "record Item { id: int32; }", module)
    compiler = Compiler.from_file(config)
    original = config.read_text(encoding="utf-8")

    with pytest.raises(SemanticError, match="Set targets.cpp.namespace") as raised:
        compiler.validate("cpp")

    assert raised.value.code == "NATIVE_NAME"
    assert compiler.validate("c").module == (module,)
    config.write_text(original + "targets: {cpp: {namespace: app::example}}\n", encoding="utf-8")
    assert compiler.validate("cpp").namespace == "app::example"


def test_owned_generation_reuses_bytes_regenerates_missing_and_protects_edits(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    compiler.generate("cpp", root)
    header = root / "demo.h"
    original = header.read_bytes()
    before = header.stat().st_mtime_ns

    compiler.generate("cpp", root)
    assert header.stat().st_mtime_ns == before

    header.unlink()
    compiler.generate("cpp", root)
    assert header.read_bytes() == original

    header.write_text("edited", encoding="utf-8")
    with pytest.raises(SemanticError) as raised:
        compiler.generate("cpp", root)
    assert raised.value.code == "OUTPUT_MODIFIED"
    assert header.read_text(encoding="utf-8") == "edited"

    compiler.generate("cpp", root, overwrite_owned=True)
    assert header.read_bytes() == original


def test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    root.mkdir()
    user_file = root / "user.txt"
    user_file.write_text("mine", encoding="utf-8")

    def assert_failure(target: str):
        with pytest.raises(SemanticError) as raised:
            compiler.generate(target, root, overwrite_owned=True)
        assert raised.value.code == "OUTPUT_UNOWNED"

    assert_failure("c")
    assert user_file.read_text() == "mine"
    user_file.unlink()
    root.rmdir()

    compiler.generate("cpp", root)
    assert_failure("c")
    user_file.write_text("mine", encoding="utf-8")
    assert_failure("cpp")
    user_file.unlink()

    manifest = root / "polyglue-manifest.json"
    correct = json.loads(manifest.read_bytes())
    invalid_inventories = [(), {}, {"../escape": "0" * 64}, {"NUL.kt": "0" * 64}, {"a": 123}, {"a": "invalid"}, {"A": "0" * 64, "a": "0" * 64}]

    for invalid in ("{", "null", " " * 65_537, *(json.dumps(dict(correct, files=files)) for files in invalid_inventories)):
        manifest.write_text(invalid, encoding="utf-8")
        assert_failure("cpp")
        assert manifest.read_text() == invalid


def test_rejects_an_oversized_generated_inventory_before_creating_a_bundle(tmp_path, monkeypatch):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    monkeypatch.setattr(generated_output, "MAX_MANIFEST_BYTES", 20)

    with pytest.raises(SemanticError) as raised:
        compiler.generate("c", root)

    assert raised.value.code == "OUTPUT_INVENTORY"
    assert not root.exists()


def test_output_rejects_symlinks_missing_parents_and_nested_bundles(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    outside = tmp_path / "outside"
    outside.mkdir()
    redirect = tmp_path / "redirect"
    redirect.symlink_to(outside, target_is_directory=True)

    def assert_bad_path(path: Path):
        with pytest.raises(SemanticError) as raised:
            compiler.generate("c", path)
        assert raised.value.code == "OUTPUT_PATH"

    assert_bad_path(redirect / "bundle")
    assert_bad_path(tmp_path / "missing-parent" / "bundle")
    assert_bad_path(Path(tmp_path.anchor))
    lock = tmp_path / ".generated.polyglue.lock"
    lock.symlink_to(outside / "not-owned")
    assert_bad_path(root)
    lock.unlink()

    compiler.generate("c", root)
    assert_bad_path(root / "nested")

    outside_file = outside / "keep"
    outside_file.write_text("unowned", encoding="utf-8")
    header = root / "demo.h"
    header.unlink()
    header.symlink_to(outside_file)
    assert_bad_path(root)
    assert outside_file.read_text() == "unowned"

    header.unlink()
    support = root / "support"
    support.rename(outside / "support")
    support.symlink_to(outside / "support", target_is_directory=True)
    assert_bad_path(root)
    assert (outside / "support/CMakeLists.txt").is_file()


def test_concurrent_generation_does_not_mutate_while_locked(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    lock = tmp_path / ".generated.polyglue.lock"

    with FileLock(lock, preserve_lock_file=True), pytest.raises(SemanticError) as raised:
        compiler.generate("c", root)

    assert raised.value.code == "OUTPUT_BUSY"
    assert not root.exists()


def test_recovers_complete_previous_bundle_after_failed_publication(tmp_path, monkeypatch):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    compiler.generate("c", root)
    header_name = "demo.h"
    previous = (root / header_name).read_bytes()
    project(tmp_path, SOURCE.replace("uint64", "uint32"))
    rename = Path.rename

    def interrupt_publish(self, target):
        if self.name == "bundle":
            raise OSError("Publication interrupted")
        return rename(self, target)

    with monkeypatch.context() as interrupted:
        interrupted.setattr(Path, "rename", interrupt_publish)
        with pytest.raises(SemanticError) as raised:
            compiler.generate("c", root)

    assert raised.value.code == "OUTPUT_WRITE"
    assert not root.exists()
    backup = tmp_path / ".generated.polyglue-previous"
    assert (backup / header_name).read_bytes() == previous
    compiler.generate("c", root)
    assert b"uint32_t accountId" in (root / header_name).read_bytes()
    assert not backup.exists()


def test_recovery_discards_verified_backup_after_success(tmp_path):
    from shutil import copytree

    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    compiler.generate("c", root)
    backup = tmp_path / ".generated.polyglue-previous"
    copytree(root, backup)

    compiler.generate("c", root)

    assert root.is_dir()
    assert not backup.exists()


def test_result_specializations_share_one_c_type_and_track_payload_shape(tmp_path):
    source = "record Session { id: string; } enum Fault { Invalid = 1 } interface Login { async start(): Result<Session, Fault>; resume(): Result<Session, Fault>; end(): Result<void, Fault>; }"
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("cpp")
    start, resume, end = plan.interfaces[0].operations
    assert len(plan.results) == 2
    assert start.result is resume.result
    assert start.result is not end.result

    cpp = tmp_path / "cpp"
    native = tmp_path / "c"
    compiler.generate("cpp", cpp)
    compiler.generate("c", native)
    assert (cpp / "demo.h").read_bytes() == (native / "demo.h").read_bytes()
    header = (cpp / "demo.hpp").read_text(encoding="utf-8")
    assert "::polyglue::Future<::polyglue::Result<::demo::Session, ::demo::Fault>> start()" in header
    assert "::polyglue::Result<void, ::demo::Fault> end()" in header
    assert "typedef struct demo_result_7_session_fault" in (cpp / "demo.h").read_text(encoding="utf-8")

    other = tmp_path / "other"
    other.mkdir()
    modified = source.replace("Invalid = 1", "Invalid = 2")
    updated = Compiler.from_file(project(other, modified)).validate("cpp")
    assert updated.interfaces[0].operations[0].result.c_name == start.result.c_name
    assert updated.interfaces[0].operations[0].async_contract != start.async_contract


def test_optional_layout_orders_dependencies_and_shares_native_abi(tmp_path):
    source = "record Filter { value: optional<Reading>; } record Reading { text: optional<string>; } interface Service { read(input: Filter): optional<Reading>; async choose(input: optional<int32>): Result<optional<int32>, optional<string>>; }"
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("cpp")
    c = tmp_path / "c"
    cpp = tmp_path / "cpp"
    swift = tmp_path / "swift"
    compiler.generate("c", c)
    compiler.generate("cpp", cpp)
    compiler.generate("swift", swift)

    options = {option.c_name: option.optional_payload for option in plan.optionals}
    assert options["demo_optional_reading"] == next(record.type for record in plan.records if record.type.cpp_name == "Reading")
    header = (c / "demo.h").read_bytes()
    assert header == (cpp / "demo.h").read_bytes() == native_header(swift).read_bytes()
    assert header.index(b"typedef struct demo_optional_string") < header.index(b"typedef struct demo_reading")
    assert header.index(b"typedef struct demo_reading") < header.index(b"typedef struct demo_optional_reading")
    assert header.index(b"typedef struct demo_optional_reading") < header.index(b"typedef struct demo_filter")
    assert "public init(value polyglueField1: Reading? = nil)" in (swift / "demo.swift").read_text(encoding="utf-8")
    assert "::std::optional<Reading> value;" in (cpp / "demo.hpp").read_text(encoding="utf-8")


def test_optional_record_operation_fingerprint_tracks_payload_layout(tmp_path):
    source = "record Reading { value: int32; } interface Service { async read(): optional<Reading>; }"
    original = Compiler.from_file(project(tmp_path / "original", source)).validate("c")
    changed = Compiler.from_file(project(tmp_path / "changed", source.replace("int32", "uint32"))).validate("c")
    assert original.optionals[0].c_name == changed.optionals[0].c_name
    assert original.interfaces[0].contract != changed.interfaces[0].contract
    assert original.interfaces[0].operations[0].async_contract != changed.interfaces[0].operations[0].async_contract


def test_interface_references_lower_to_owned_provider_tickets_with_mutual_contracts(tmp_path):
    source = "record Badge { label: string; owner: Greeter; } interface Greeter { greet(name: string): string; peer(): Registry; } interface Registry { wrap(greeter: Greeter): Badge; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    greeter = plan.interfaces[0].operations[1].result
    badge = plan.records[0]

    assert (greeter.c_name, greeter.owned_name, greeter.interface) == ("polyglue_token", "polyglue_token", "demo_registry")
    assert badge.type.captures_providers and badge.type.owned_name == "demo_badge_owned"
    assert {item.identity for item in plan.fingerprints} == {("demo", "Badge"), ("demo", "Greeter"), ("demo", "Registry")}
    assert plan.interfaces[0].contract != plan.interfaces[1].contract


def test_callbacks_lower_to_invoke_tables_with_parameter_lifetimes(tmp_path):
    source = 'callback Progress(done: int64): bool; interface Downloader { run(progress: Progress): void; keep(@ownership("retained") progress: Progress): void; once(@ownership("one-shot") progress: Progress): void; }'
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("cpp")
    downloader, progress = plan.interfaces

    assert (progress.c_name, progress.callback, [operation.function for operation in progress.operations]) == ("demo_progress", True, ["demo_progress_invoke"])
    assert [operation.arguments[0].type.lifetime for operation in downloader.operations] == ["scoped", "retained", "one-shot"]
    assert len({item.semantic for item in plan.fingerprints}) == 2


NAMING = "targets:\n  c: {}\n  cpp:\n    naming:\n      types: {suffix: Model}\n      interfaces: {prefix: I, suffix: ''}\n      methods: snake_case\n      async_methods: {case: PascalCase, suffix: Async}\n      fields: snake_case\n      parameters: snake_case\n      enum_values: SCREAMING_SNAKE_CASE\n      constants: {case: PascalCase, prefix: k}\n"


def test_cpp_naming_changes_public_names_and_keeps_the_c_abi(tmp_path):
    source = "record UserProfile { displayName: string; } enum State { NotReady = 0 } const max_users: int32 = 3; interface Store { findUser(userId: int32): UserProfile; async loadAll(): int32; }"
    plain = Compiler.from_file(project(tmp_path / "plain", source))
    named_config = project(tmp_path / "named", source)
    named_config.write_text(named_config.read_text(encoding="utf-8") + NAMING, encoding="utf-8")
    named = Compiler.from_file(named_config)
    plan = named.validate("cpp")
    find, load = plan.interfaces[0].operations

    assert (plan.records[0].type.cpp_name, plan.records[0].fields[0].cpp_name) == ("UserProfileModel", "display_name")
    assert (plan.enums[0].type.cpp_name, plan.enums[0].members[0].cpp_name) == ("StateModel", "NOT_READY")
    assert (plan.interfaces[0].cpp_name, find.cpp_name, find.arguments[0].cpp_name, load.cpp_name) == ("IStore", "find_user", "user_id", "LoadAllAsync")
    assert named.validate("c").records[0].type.cpp_name == "UserProfile" and (plan.constants[0].c_name, plan.constants[0].cpp_name) == ("DEMO_MAX_USERS", "kMaxUsers")
    assert [item.abi for item in plan.fingerprints] == [item.abi for item in plain.validate("cpp").fingerprints]
    assert all(left.public != right.public for left, right in zip(plan.fingerprints, plain.validate("cpp").fingerprints, strict=True))

    plain.generate("cpp", tmp_path / "plain-cpp")
    named.generate("cpp", tmp_path / "named-cpp")
    assert (tmp_path / "plain-cpp/demo.h").read_bytes() == (tmp_path / "named-cpp/demo.h").read_bytes()
    assert "virtual ::polyglue::Future<int32_t> LoadAllAsync()" in (tmp_path / "named-cpp/demo.hpp").read_text(encoding="utf-8")


@pytest.mark.parametrize(
    ("naming", "message"),
    [
        ("{methods: kebab-case}", "targets.cpp.naming.methods.case must be one of"),
        ("{types: {prefix: 'A-'}}", "targets.cpp.naming.types.prefix must contain only"),
        ("{types: {suffix: 3}}", "targets.cpp.naming.types.suffix must contain only"),
        ("{namespaces: snake_case}", "Unknown or unsupported targets.cpp.naming keys: namespaces"),
        ("{types: {style: snake_case}}", "Unknown or unsupported targets.cpp.naming.types keys: style"),
    ],
)
def test_cpp_naming_rejects_invalid_settings(tmp_path, naming, message):
    config = project(tmp_path, "record Item { id: int32; }")
    config.write_text(config.read_text(encoding="utf-8") + f"targets: {{cpp: {{naming: {naming}}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(config).validate("cpp")


def test_cpp_naming_rejects_invalid_identifiers_and_other_scopes(tmp_path):
    config = project(tmp_path, "interface Store { load(): int32; }")
    original = config.read_text(encoding="utf-8")
    config.write_text(original + "targets: {cpp: {naming: {methods: {prefix: '9'}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Name cannot be emitted as a public cpp identifier: 9load") as raised:
        Compiler.from_file(config).validate("cpp")

    assert raised.value.code == "NATIVE_NAME"

    config.write_text(original + "targets: {c: {naming: {methods: snake_case}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="Unknown or unsupported"):
        Compiler.from_file(config).validate("cpp")


def test_include_prefix_publishes_umbrella_headers_under_include(tmp_path):
    config = project(tmp_path, SOURCE, "app.async_store")
    config.write_text(config.read_text(encoding="utf-8") + "targets:\n  c: {include_prefix: app/store}\n  cpp: {include_prefix: app/store}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)

    assert compiler.generate("c", tmp_path / "c") == ("include/app/store/async-store.h", "polyglue-abi.json", "polyglue-integration.cmake")
    assert compiler.generate("cpp", tmp_path / "cpp") == ("include/app/store/async-store.h", "polyglue-abi.json", "include/app/store/async-store.hpp", "polyglue-integration.cmake")
    assert "#include <app/store/async-store.h>\n" in (tmp_path / "cpp/include/app/store/async-store.hpp").read_text(encoding="utf-8")
    assert (tmp_path / "c/include/app/store/async-store.h").read_bytes() == (tmp_path / "cpp/include/app/store/async-store.h").read_bytes()


@pytest.mark.parametrize("prefix", ["../app", "App/store", "app//store", "/app", "app/store/", "a/b/c/d/e/f/g/h/i", "''"])
def test_include_prefix_rejects_unsafe_paths(tmp_path, prefix):
    config = project(tmp_path)
    config.write_text(config.read_text(encoding="utf-8") + f"targets: {{cpp: {{include_prefix: {prefix}}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="targets.cpp.include_prefix"):
        Compiler.from_file(config).validate("cpp")


def test_importing_modules_include_dependency_headers_and_namespaces(tmp_path):
    domain = "record User { id: uint64; name: string; active: bool; } enum Role { Admin = 1 } interface Clock { now(): int64; }"
    repository = "import domain.User; import domain.Role; import domain.Clock; record Account { owner: User; role: Role; } interface Users { find(id: uint64): User; save(account: Account): Role; clock(): Clock; }"
    root = tmp_path / "layers"
    config = layered_project(root, repository)
    (root / "domain/main.idl").write_text(domain, encoding="utf-8")
    (root / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets:\n  c: {prefix: dom, include_prefix: app/domain}\n  cpp: {namespace: app::domain, include_prefix: app/domain}\n", encoding="utf-8")
    (root / "repository/module.yaml").write_text("module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets:\n  c: {include_prefix: app/repository}\n  cpp: {include_prefix: app/repository}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)
    compiler.generate("cpp", tmp_path / "out", module=("repository",))
    header = (tmp_path / "out/include/app/repository/repository.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out/include/app/repository/repository.hpp").read_text(encoding="utf-8")

    assert "#include <app/domain/domain.h>\n" in header and "dom_user owner;" in header
    assert "typedef struct dom_user" not in header and "polyglue_private_check_dom_user(value.owner, total)" in header
    assert "#include <app/domain/domain.hpp>\n" in cpp and "::app::domain::User owner;" in cpp
    assert "::app::domain::detail::Conversion<dom_user>::toNative(value.owner)" in cpp and "::app::domain::detail::Bridge<dom_clock_table>::fromOwner(" in cpp

    (root / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets:\n  c: {prefix: identity, include_prefix: core/identity}\n  cpp: {namespace: core::identity, include_prefix: core/identity}\n", encoding="utf-8")
    compiler.generate("cpp", tmp_path / "moved", module=("repository",))
    moved = (tmp_path / "moved/include/app/repository/repository.hpp").read_text(encoding="utf-8")
    assert "#include <core/identity/domain.h>\n" in (tmp_path / "moved/include/app/repository/repository.h").read_text(encoding="utf-8")
    assert "identity_user owner;" in (tmp_path / "moved/include/app/repository/repository.h").read_text(encoding="utf-8")
    assert "#include <core/identity/domain.hpp>\n" in moved and "::core::identity::User owner;" in moved


def test_lists_of_imported_enums_and_flags_name_the_defining_namespace(tmp_path):
    domain = "enum Role { Admin = 1, Guest = 2 } flags Access { Read = 1 }"
    repository = "import domain.Role; import domain.Access; interface Users { roles(values: list<Role>): list<Role>; access(values: list<Access>): list<Access>; }"
    root = tmp_path / "layers"
    config = layered_project(root, repository)
    (root / "domain/main.idl").write_text(domain, encoding="utf-8")
    (root / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets:\n  cpp: {namespace: app::domain, include_prefix: app/domain}\n", encoding="utf-8")
    (root / "repository/module.yaml").write_text("module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets:\n  cpp: {namespace: app::repository, include_prefix: app/repository}\n", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "out", module=("repository",))
    cpp = (tmp_path / "out/include/app/repository/repository.hpp").read_text(encoding="utf-8")

    assert "::std::vector<::app::domain::Role> roles(::std::vector<::app::domain::Role> values)" in cpp
    assert "static ::app::domain::Role decode(" in cpp and "return ::app::domain::Access::fromBits(value);" in cpp
    assert "::app::repository::Role" not in cpp and "::app::repository::Access" not in cpp


def test_diamond_dependencies_are_lowered_once_and_included_through_each_path(tmp_path):
    modules = {"base": ("record Id { value: uint64; }", []), "left": ("import base.Id; record Left { id: Id; }", ["base"]), "right": ("import base.Id; record Right { id: Id; }", ["base"]), "top": ("import left.Left; import right.Right; interface Join { pair(left: Left, right: Right): bool; }", ["left", "right"])}

    for name, (source, dependencies) in modules.items():
        project(tmp_path / name, source, name)
        edges = "".join(f"  {dependency}: {{path: ../{dependency}/module.yaml}}\n" for dependency in dependencies)
        (tmp_path / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n" + (f"dependencies:\n{edges}" if edges else "") + f"targets: {{c: {{include_prefix: app/{name}}}}}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "top/module.yaml").generate("c", tmp_path / "out")
    header = (tmp_path / "out/include/app/top/top.h").read_text(encoding="utf-8")

    assert "#include <app/left/left.h>\n#include <app/right/right.h>\n" in header
    assert "left_left arg1, right_right arg2" in header


def test_streams_lower_to_typed_helpers_for_supported_elements(tmp_path):
    source = "enum Unit { Celsius = 1 } record Reading { value: float64; unit: Unit; } interface Sensor { readings(): Stream<Reading>; ticks(): Stream<int64>; units(): Stream<Unit>; more(): Stream<int64>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert [stream.stream for stream in plan.streams] == ["demo_stream_reading", "demo_stream_int64", "demo_stream_unit"]
    assert plan.interfaces[0].operations[0].result.owned_name == "polyglue_token"
    assert any(item.name == "demo_stream_int64_event" for item in AbiInventory(plan).types)


def test_streams_reject_callback_elements(tmp_path):
    source = "callback Tick(value: int32): void; interface Sensor { readings(): Stream<Tick>; }"

    with pytest.raises(SemanticError, match="Stream elements with callbacks or tokens are not implemented"):
        Compiler.from_file(project(tmp_path, source)).validate("cpp")


def test_buffers_lower_to_views_and_shared_references(tmp_path):
    source = "record Frame { width: int32; pixels: DataRef; } interface Processor { checksum(data: DataView): uint32; invert(data: MutableDataView): void; frame(pixels: DataRef): Frame; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    checksum, invert, frame = plan.interfaces[0].operations

    assert [checksum.arguments[0].type.c_name, invert.arguments[0].type.c_name, frame.arguments[0].type.c_name] == ["polyglue_bytes_view", "polyglue_mutable_bytes_view", "polyglue_token"]
    assert plan.uses_buffers and plan.records[0].type.captures_buffers and "demo_frame" in plan.checked_types()


def test_record_lists_order_layouts_and_reject_managed_targets(tmp_path):
    source = "record Point { x: int32; } record Shape { points: list<Point>; } interface Canvas { shapes(): list<Shape>; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [layout.c_name if hasattr(layout, "c_name") else layout.type.c_name for layout in plan.value_layouts] == ["demo_point", "demo_list_point", "demo_shape", "demo_list_shape"]
    assert [item.c_name for item in plan.record_lists] == ["demo_list_point", "demo_list_shape"] and not plan.optionals
    inventory = {item.name: item for item in AbiInventory(plan).types}
    assert inventory["demo_list_point"].layouts[0].size == 16 and inventory["demo_list_shape_owned"].ownership == "owned"

    for name, declarations in (("field", "record Point { x: int32; } record Shape { points: list<Point>; }"), ("result", "enum Failure { Missing = 1 } record Point { x: int32; } interface Canvas { load(): Result<list<Point>, Failure>; }")):
        Compiler.from_file(project(tmp_path / name, declarations)).validate("wasm")


def test_variants_lower_tagged_cases_with_owned_and_plain_layouts(tmp_path):
    source = "variant Reply { Text: string; Count: int32; Other: int32; Nothing; } variant Toggle { On; Off; } interface Service { reply(toggle: Toggle): Reply; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    reply = next(record for record in plan.records if record.type.c_name == "demo_reply")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [(case.logical_name, case.type.c_name) for case in reply.fields] == [("Text", "polyglue_bytes_view"), ("Count", "int32_t"), ("Other", "int32_t"), ("Nothing", "void")]
    assert reply.type.owned_name == "demo_reply_owned" and {"demo_reply", "demo_toggle"} <= plan.checked_types()
    assert inventory["demo_reply_owned"].tags == (0, 1, 2, 3) and [field.name for field in inventory["demo_reply_owned"].layouts[0].fields] == ["initialized", "tag", "payload"]
    assert [field.name for field in inventory["demo_toggle"].layouts[0].fields] == ["tag"] and inventory["demo_toggle"].ownership == "value"
    assert next(node for node in plan.fingerprints if node.identity == ("demo", "Reply")).semantic != next(node for node in plan.fingerprints if node.identity == ("demo", "Toggle")).semantic


def test_variant_result_cases_share_the_result_codecs_of_operations(tmp_path):
    source = "enum Gap { Missing = 1 } variant Reply { Pick: Result<int32, Gap>; Nothing; } interface Service { reply(reply: Reply): Reply; pick(): Result<int32, Gap>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    reply = next(record for record in plan.records if record.type.c_name == "demo_reply")
    pick = reply.fields[0].type

    assert pick.result_arguments and [result.c_name for result in plan.results].count(pick.c_name) == 1


# C and C++ variants hold callbacks that their reader owns, and the managed targets do not yet.
@pytest.mark.parametrize(("source", "target", "message"), [("callback Done(): void; variant Reply { Done: Done; }", "kotlin", "Variant payloads with callbacks are not implemented"), ("variant Reply { One; One; }", "cpp", "NATIVE_NAME_COLLISION|Duplicate")])
def test_variants_reject_unsupported_payloads(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_temporal_types_lower_to_checked_epoch_values(tmp_path):
    source = "record Event { day: date; at: timestamp; length: duration; } interface Calendar { next(day: date): date; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [(field.type.c_name, field.type.temporal) for field in plan.records[0].fields] == [("polyglue_date", "date"), ("polyglue_timestamp", "timestamp"), ("polyglue_duration", "duration")]
    assert "demo_event" in plan.checked_types()


# A list of dates, times, uuid values, sets or maps packs each element in place, as a list of records does.
def test_packed_value_lists_lower_like_record_lists(tmp_path):
    source = "record Week { days: list<date>; ids: optional<list<uuid>>; } interface Calendar { group(rows: list<map<string, int32>>): list<set<int32>>; week(): Week; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")
    days, ids = (field.type for field in plan.records[0].fields)

    assert (days.c_name, days.record_element.temporal) == ("demo_list_date", "date")
    assert ids.optional_payload.record_element.uuid
    assert plan.interfaces[0].operations[0].result.record_element.set_key.c_name == "int32_t"


def test_public_constants_render_exact_c_and_cpp_values(tmp_path):
    source = """
    enum Mode { Ready = 7 }
    flags Access { Read = 1, Write = 2 }
    const Low: int64 = -9223372036854775808;
    const High: uint64 = 18446744073709551615;
    const Count: int16 = -3;
    const Enabled: bool = false;
    const Ratio: float32 = 0.5;
    const Zero: float64 = -0.0;
    const Name: string = "a\\"?\\u00e9";
    const Initial: Mode = Mode.Ready;
    const Granted: Access = Access.Write;
    const Primes: array<int32> = [2, 3];
    const Labels: list<string> = ["x"];
    const Nothing: list<Mode> = [];
    interface Service { run(): void; }
    """
    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert "#define DEMO_LOW INT64_MIN\n" in header
    assert "#define DEMO_HIGH UINT64_C(18446744073709551615)\n" in header and "#define DEMO_COUNT INT16_C(-3)\n" in header and "#define DEMO_ENABLED UINT8_C(0)\n" in header
    assert "#define DEMO_RATIO 0x1.0000000000000p-1f\n" in header and "#define DEMO_ZERO (-0x0.0p+0)\n" in header
    assert 'static const polyglue_bytes_view DEMO_NAME = { (const uint8_t *)"a\\042\\077\\303\\251", UINT64_C(5) };' in header
    assert "#define DEMO_INITIAL DEMO_MODE_READY\n" in header and "#define DEMO_GRANTED ((demo_access)UINT32_C(2))\n" in header
    assert "static const demo_array_int32 DEMO_PRIMES = { polyglue_private_constant_demo_primes, UINT64_C(2) };" in header
    assert "static const demo_list_mode DEMO_NOTHING = { NULL, UINT64_C(0) };" in header
    assert "inline constexpr int64_t LOW = INT64_MIN;" in cpp and "inline constexpr bool ENABLED = false;" in cpp and "inline constexpr Mode INITIAL = static_cast<Mode>(7);" in cpp
    assert "inline constexpr Access GRANTED = Access::fromBits(UINT32_C(2));" in cpp and 'inline constexpr ::std::string_view NAME{ "a\\042\\077\\303\\251", 5 };' in cpp
    assert 'inline const ::std::vector<::std::string> LABELS{ ::std::string("x", 1) };' in cpp and "inline const ::std::vector<Mode> NOTHING{};" in cpp and "#include <string_view>" in cpp


def test_public_constants_join_the_contract_and_reject_unsupported_forms(tmp_path):
    base = "const Limit: int32 = 1; interface Service { run(): void; }"
    previous = Compiler.from_file(project(tmp_path / "previous", base)).validate("cpp")
    updated = Compiler.from_file(project(tmp_path / "updated", base.replace("= 1", "= 2"))).validate("cpp")
    fingerprint = {node.identity: node for node in previous.fingerprints}[("demo", "Limit")]

    assert [(constant.c_name, constant.cpp_name) for constant in previous.constants] == [("DEMO_LIMIT", "LIMIT")]
    assert fingerprint.semantic != {node.identity: node for node in updated.fingerprints}[("demo", "Limit")].semantic

    cases = (
        ("cpp", "const Maybe: optional<list<int32>> = null; interface Service { run(): void; }", "Public constants of this type are not implemented"),
        ("cpp", "record Entry { id: int32; } const Entries: list<Entry> = []; interface Service { run(): void; }", "Public constants of this type are not implemented"),
        ("c", "enum Mode { Ready = 1 } const ModeReady: int32 = 1; interface Service { run(): void; }", "Native identifier collision: DEMO_MODE_READY"),
    )

    for index, (target, source, message) in enumerate(cases):
        with pytest.raises(SemanticError, match=message):
            Compiler.from_file(project(tmp_path / f"case-{index}", source)).validate(target)


def test_interface_inheritance_orders_bases_and_advertises_views(tmp_path):
    source = "interface Dog : Animal { bark(): int32; name(): int32; } interface Animal : Named { legs(): int32; } interface Named { name(): int32; } interface Other { run(): void; }"
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    interfaces = {interface.cpp_name: interface for interface in plan.interfaces}
    names = [interface.cpp_name for interface in plan.interfaces]
    inventory = {item.name: item for item in AbiInventory(plan).types}
    nodes = {node.identity: node for node in plan.fingerprints}

    assert names.index("Named") < names.index("Animal") < names.index("Dog")
    assert [operation.cpp_name for operation in interfaces["Dog"].operations] == ["bark"] and [ancestor.cpp_name for ancestor in interfaces["Dog"].ancestors] == ["Animal", "Named"]
    assert [field.name for field in inventory["demo_dog_table"].layouts[0].fields] == ["header", "base", "bark"]
    assert nodes[("demo", "Dog")].abi != nodes[("demo", "Other")].abi and interfaces["Other"].ancestors == ()

    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")
    assert "{ demo_named_contract(), table ? &table->base.base.header : NULL }," in header and "destroy, 0u, NULL," in header
    assert "class Dog : public Animal {" in cpp and "static ::std::shared_ptr<Dog> cast(const ::std::shared_ptr<Named>& value);" in cpp
    assert "if (call.table == &Bridge<demo_dog_table>::table().base.base.header) {" in cpp


# An interface that inherits an async operation is async itself: its provider extends the provider of an async base or the class of a synchronous one, and its table embeds an entry of its own for every inherited operation.
def test_cpp_async_interfaces_inherit_through_their_providers_and_base_views(tmp_path):
    source = "interface Worker { async run(n: int32): int32; } interface Foreman : Worker { crewSize(): int32; } interface Shift { hours(): int32; } interface NightShift : Shift { async clockIn(): string; }"
    output = tmp_path / "cpp"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert "class Provider : public Worker::Provider {" in cpp and "class Provider : public Shift {" in cpp
    assert "virtual ::polyglue::Future<int32_t> run(int32_t n) = 0;" in cpp and "static ::std::shared_ptr<Foreman> wrap(::std::shared_ptr<Provider> provider);" in cpp
    assert "{ {::polyglue::abi::abiVersion, sizeof(demo_worker_table)}, polyglue_bridge_demo_foreman_demo_worker_run }," in cpp
    assert "polyglue_bridge_demo_foreman_demo_worker_run(void* cookie, polyglue_token completion, polyglue_token execution, int32_t arg1) noexcept {\n    auto& provider = *static_cast<polyglue_holder_demo_foreman*>(cookie)->provider;" in cpp
    assert "::polyglue::abi::Token polyglueBind(::polyglue::detail::ProviderScope& providers, const ::std::shared_ptr<Shift>& self) const override;" in cpp
    assert "if (call.table == &Bridge<demo_night_shift_table>::table().base.header) {" not in cpp


def test_async_static_operations_start_on_the_statics_provider_in_the_process_runtime(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input", "interface Weather +cpp { static async forecast(days: int32): string; }"))
    compiler.generate("cpp", tmp_path / "cpp")
    header = (tmp_path / "cpp" / "demo.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "cpp" / "demo.hpp").read_text(encoding="utf-8")
    statics = (tmp_path / "cpp" / "demo.cpp").read_text(encoding="utf-8")

    assert "static inline polyglue_status demo_weather_forecast(int32_t arg1, polyglue_token *operation) {" in header
    assert "return demo_weather_statics_forecast_start(context, owner, cancellation, arg1, operation);" in header
    assert "static void forecast(int32_t days, ::polyglue::Completion<::std::string> completion);" in cpp
    assert "inline ::polyglue::Future<::std::string> Weather::forecast(int32_t polyglueArg1) {" in cpp
    assert "::demo::Weather::forecast(::std::move(copied1), ::std::move(completionOwner));" in statics


def test_an_interface_inherits_a_base_from_another_module(tmp_path):
    config = layered_project(tmp_path / "layered", "import domain.Clock; interface Watch : Clock { tick(): void; }")
    analysis, manifests, _ = load_source_config(config)
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    plan = lower_native(analysis, SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), "cpp", ("repository",), c_prefixes)
    watch = next(interface for interface in plan.interfaces if interface.cpp_name == "Watch")

    # The base crosses only as the class the derived interface extends, so the module imports it for that alone.
    assert [ancestor.identity for ancestor in watch.ancestors] == ["domain.Clock"]
    assert [native_type.identity for item in plan.imports for native_type in item.types] == [("domain", "Clock")]


def test_generic_records_lower_concrete_instances_and_aliases(tmp_path):
    source = """
    record User { id: int32; }
    record Page<T> { items: list<T>; total: int32 = 0; }
    record Pair<A, B> { first: A; second: B; }
    specialize Page<User> as UserPage;
    private specialize Pair<int32, User> as Hidden;
    record Holder { page: UserPage; nested: Page<Page<int32>>; pairs: list<Pair<User, int32>>; maybe: optional<Pair<int32, User>>; deep: Page<UserPage>; grouped: Pair<list<User>, int32>; }
    interface Service { load(): Page<string>; share(): Pair<DataRef, int32>; }
    """
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    records = {record.type.c_name: record for record in plan.records}
    holder = records["demo_holder"]

    assert {"demo_page_user", "demo_page_page_int32", "demo_page_int32", "demo_pair_user_int32", "demo_pair_int32_user", "demo_page_string", "demo_pair_data_ref_int32"} <= records.keys()
    assert [field.type.c_name for field in holder.fields[:2]] == ["demo_page_user", "demo_page_page_int32"] and holder.fields[2].type.record_element.cpp_name == "Pair<User, int32_t>"
    assert holder.fields[5].type.cpp_name == "Pair<::std::vector<User>, int32_t>"
    assert holder.fields[4].type.cpp_name == "Page<Page<User>>" and records["demo_page_page_int32"].type.cpp_name == "Page<Page<int32_t>>" and records["demo_page_user"].fields[1].default.payload == 0
    assert plan.templates == (("Page", ("T",)), ("Pair", ("A", "B"))) and [(alias.c_name, alias.cpp_name, alias.type.cpp_name) for alias in plan.aliases] == [("demo_user_page", "UserPage", "Page<User>")]
    assert ("demo", "demo.Page<demo.User>") in {node.identity for node in plan.fingerprints} and ("demo", "UserPage") not in {node.identity for node in plan.fingerprints}

    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")
    assert "typedef demo_page_user demo_user_page;" in header and "demo_hidden" not in header
    assert "template <typename A, typename B>\nstruct Pair;" in cpp and "template <>\nstruct Page<::demo::User> {" in cpp and "using UserPage = Page<::demo::User>;" in cpp and "    explicit Page(" in cpp


def generic_modules(root: Path, base: str, consumer: str) -> Path:
    root.mkdir()
    project(root / "base", base, "base")
    project(root / "consumer", consumer, "consumer")
    (root / "consumer" / "module.yaml").write_text("module: {name: consumer}\nsources: [main.idl]\ndependencies: {base: {path: ../base/module.yaml}}\n", encoding="utf-8")
    return root


def test_an_importing_module_uses_the_instance_its_dependency_owns(tmp_path):
    root = generic_modules(tmp_path / "modules", "record Box<T> { item: T; } specialize Box<int32> as IntBox;", "import base.Box; interface Shop { swap(box: Box<int32>): Box<int32>; }")
    analysis, manifests, _ = load_source_config(root / "consumer" / "module.yaml")
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    plan = lower_native(analysis, SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), "cpp", ("consumer",), c_prefixes)
    imported = plan.imports[0]

    # The consumer generates no copy: the instance and its specialize name come from the module that owns them.
    assert plan.records == () and [native_type.c_name for native_type in imported.types] == ["base_box_int32"]
    assert [alias.cpp_name for alias in imported.aliases] == ["IntBox"]
    assert InstanceNaming.plan(plan).interfaces[0].operations[0].result.cpp_name == "BoxInt32"


def test_a_specialize_must_be_reachable_from_every_use(tmp_path):
    root = generic_modules(tmp_path / "modules", "record Box<T> { item: T; } record Holder { box: Box<int32>; }", "import base.Box; specialize Box<int32> as IntBox;")

    with pytest.raises(SemanticError, match="consumer specializes base.Box<int32>, but base uses it without depending on consumer") as error:
        load_source_config(root / "consumer" / "module.yaml")

    assert error.value.diagnostic.code == "GENERIC_OWNER"


def test_a_module_specializes_a_generic_record_of_another_module_in_its_namespace(tmp_path):
    root = tmp_path / "modules"
    root.mkdir()
    project(root / "base", "record Box<T> { item: T; }", "base")
    project(root / "consumer", "import base.Box; record User { id: int32; } specialize Box<User> as UserBox;", "consumer")
    (root / "base" / "module.yaml").write_text("module: {name: base}\nsources: [main.idl]\ntargets: {cpp: {namespace: app::base, include_prefix: app/base}}\n", encoding="utf-8")
    (root / "consumer" / "module.yaml").write_text("module: {name: consumer}\nsources: [main.idl]\ndependencies: {base: {path: ../base/module.yaml}}\ntargets: {cpp: {namespace: app::consumer}}\n", encoding="utf-8")
    Compiler.from_file(root / "base" / "module.yaml").generate("cpp", tmp_path / "base")
    Compiler.from_file(root / "consumer" / "module.yaml").generate("cpp", tmp_path / "consumer")
    base = (tmp_path / "base/include/app/base/base.hpp").read_text(encoding="utf-8")
    consumer = (tmp_path / "consumer/consumer.hpp").read_text(encoding="utf-8")

    # The defining module declares its template although it owns no instance, and the consumer specializes it in the template's own namespace.
    assert "template <typename T>\nstruct Box;" in base
    assert "#include <app/base/base.hpp>" in consumer and "}  // namespace app::consumer\n\nnamespace app::base {\n\ntemplate <>\nstruct Box<::app::consumer::User> {\n    ::app::consumer::User item;" in consumer
    assert "using UserBox = ::app::base::Box<::app::consumer::User>;" in consumer and "typedef consumer_box_user consumer_user_box;" in (tmp_path / "consumer/consumer.h").read_text(encoding="utf-8")


def test_explicit_names_apply_to_their_own_target_only(tmp_path):
    record_source = '@c.name("account") @cpp.name("Account") record UserRecord { @c.name("user_id") @cpp.name("userId") id: uint64; } interface Store { find(id: uint64): UserRecord; }'
    source = record_source + ' variant Reply { @c.name("plain") Text: string; @cpp.name("Count") @c.name("total") Number: int32; } callback Done(): void; interface Worker { run(@c.name("handler") @ownership("retained") done: Done): void; }'
    cpp = Compiler.from_file(project(tmp_path / "cpp", source)).validate("cpp")
    c = Compiler.from_file(project(tmp_path / "c", source)).validate("c")
    swift = Compiler.from_file(project(tmp_path / "swift", record_source)).validate("swift")
    record = next(item for item in cpp.records if not item.type.variant)
    reply = next(item for item in cpp.records if item.type.variant)
    worker = next(item for item in cpp.interfaces if item.cpp_name == "Worker")

    assert (record.type.c_name, record.type.cpp_name, record.fields[0].c_name, record.fields[0].cpp_name) == ("demo_account", "Account", "user_id", "userId")
    assert [(case.c_name, case.cpp_name) for case in reply.fields] == [("plain", "Text"), ("total", "Count")]
    assert (worker.operations[0].arguments[0].c_name, worker.operations[0].arguments[0].type.lifetime) == ("handler", "retained")
    assert [(item.type.c_name, item.type.cpp_name) for item in c.records if not item.type.variant] == [("demo_account", "UserRecord")]
    assert [(item.type.c_name, item.type.cpp_name) for item in swift.records] == [("demo_account", "UserRecord")]


@pytest.mark.parametrize(
    ("source", "target", "code", "message"),
    [
        ('record User { @c.name("b") a: int32; b: int32; }', "c", "NATIVE_NAME_COLLISION", "Native identifier collision: b"),
        ('record User { @cpp.name("count") a: int32; count: int32; }', "cpp", "NATIVE_NAME_COLLISION", "Native identifier collision: count"),
        ('record User { @cpp.name("2x") a: int32; }', "cpp", "NATIVE_NAME", "@cpp.name must be a valid identifier: 2x"),
        ('record User { @c.name("delete") a: int32; }', "c", "NATIVE_NAME", "@c.name must be a valid identifier: delete"),
    ],
)
def test_explicit_names_keep_collision_and_target_checks(tmp_path, source, target, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(project(tmp_path, source)).validate(target)

    assert raised.value.code == code


def test_overloads_get_signature_c_names_and_real_cpp_overloads(tmp_path):
    source = 'interface Session { id(): int32; } enum Mode { On = 1 } record User { id: int32; } interface Service { find(id: uint64): int32; find(user: User, mode: optional<Mode>): int32; find(session: Session, data: DataView): int32; find(): int32; @c.name("lookup") find(name: string): int32; other(): void; }'
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    service = next(interface for interface in plan.interfaces if interface.cpp_name == "Service")

    assert [operation.c_name for operation in service.operations] == ["findUint64", "findUserOptionalMode", "findSessionDataview", "findVoid", "lookup", "other"]
    assert {operation.cpp_name for operation in service.operations} == {"find", "other"} and service.operations[0].function == "demo_service_find_uint64"


# The base keeps its C name when a derived interface overloads its operation, and C++ brings the hidden base overloads back into scope.
def test_an_inherited_overload_gets_its_own_c_name_and_keeps_the_base_in_scope(tmp_path):
    source = "interface Animal { name(): string; } interface Dog : Animal { name(formal: bool): string; } interface Lantern { async light(minutes: int32): int32; } interface StormLantern : Lantern { async light(minutes: int32, dimmed: bool): int32; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    compiler.generate("cpp", output)
    plan = compiler.validate("cpp")
    dog = next(interface for interface in plan.interfaces if interface.cpp_name == "Dog")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert [operation.function for operation in (*dog.operations, *dog.ancestors[0].operations)] == ["demo_dog_name_bool", "demo_animal_name"]
    assert "    using Animal::name;\n" in cpp and "        using Lantern::Provider::light;\n" in cpp and dog.ancestors[0].inherited_overloads == ()


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Service { find(id: int32): int32; find(name: string): int32; }", "wasm", "Overloaded operation find needs @javascript.name on every overload for the wasm target"),
        ("interface Service { find(id: int32): int32; find(name: string): int32; }", "python", "Overloaded operation find needs @python.name on every overload for the python target"),
        ("callback First(): void; callback Second(): void; interface Service { run(done: First): void; run(done: Second): void; }", "cpp", "Native identifier collision: run"),
        ('interface Service { find(id: int32): int32; @c.name("find_int32") lookup(): int32; find(name: string): int32; }', "c", "Native identifier collision: find_int32"),
        ("callback First(): void; callback Second(): void; interface Parent { run(done: First): void; } interface Child : Parent { run(done: Second): void; }", "cpp", "Native identifier collision: run"),
        ("interface Parent { find(id: int32): int32; } interface Child : Parent { find(name: string): int32; }", "dart", "Overloaded operation find needs @dart.name on every overload for the dart target"),
        ('interface Parent { find(id: int32): int32; } interface Child : Parent { @dart.name("find") find(name: string): int32; }', "dart", "Native identifier collision: find"),
    ],
)
def test_overloads_reject_unsupported_targets_and_colliding_mappings(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_cancellation_tokens_are_checked_retained_and_observed(tmp_path):
    source = "interface Downloader { probe(cancellation: CancellationToken): int32; async download(size: int32, cancellation: CancellationToken): int32; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert plan.uses_cancellation and [argument.type.cpp_name for argument in plan.interfaces[0].operations[1].arguments] == ["int32_t", "::polyglue::CancellationToken"]
    assert "#include <polyglue/cancellation.h>" in header and "    if (requested1) {\n        return POLYGLUE_CANCELLED;" in header
    assert "polyglue_cancel_token_retain(arg2, &retained2)" in header and "demo_downloader_download_arguments_destroy(arguments);" in header
    assert "polyglue_async_start_observing(prepared, cancellation ? *cancellation : arg2, operation)" in header
    assert "#include <polyglue/cancellation.hpp>" in cpp and "::polyglue::detail::CancellationAbi::retain(arg1)" in cpp


@pytest.mark.parametrize(
    ("source", "target"),
    [
        ("record Job { cancellation: CancellationToken; }", "cpp"),
        ("interface Service { token(): CancellationToken; }", "cpp"),
        ("interface Service { run(token: optional<CancellationToken>): void; }", "cpp"),
        ("interface Service { run(first: CancellationToken, second: CancellationToken): void; }", "cpp"),
        ("record Box<T> { item: T; } interface Service { run(box: Box<CancellationToken>): void; }", "cpp"),
        ("variant Reply { Token: CancellationToken; }", "cpp"),
    ],
)
def test_cancellation_tokens_reject_positions_other_than_one_direct_parameter(tmp_path, source, target):
    with pytest.raises(SemanticError, match="CancellationToken|Generic arguments|Variant payloads") as raised:
        Compiler.from_file(project(tmp_path, source)).validate(target)

    assert raised.value.code == "NATIVE_UNSUPPORTED"


def test_interface_references_cross_optionals_results_and_lists(tmp_path):
    source = "interface Greeter { greet(): int32; } enum Failure { Missing = 1 } record Slot { greeter: optional<Greeter>; team: list<Greeter>; } interface Registry { find(): optional<Greeter>; load(): Result<Greeter, Failure>; all(slot: Slot): list<Greeter>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    registry = next(interface for interface in plan.interfaces if interface.cpp_name == "Registry")
    find, load, all_greeters = registry.operations

    assert (find.result.c_name, find.result.captures_providers) == ("demo_optional_greeter", True)
    assert (load.result.c_name, load.result.captures_providers) == ("demo_result_7_greeter_failure", True)
    assert (all_greeters.result.c_name, all_greeters.result.record_element.interface, all_greeters.result.captures_providers) == ("demo_list_greeter", "demo_greeter", True)
    assert plan.records[0].type.captures_providers


def test_data_refs_cross_optionals_results_lists_and_async_operations(tmp_path):
    source = "enum Failure { Missing = 1 } record Page { cover: optional<DataRef>; chunks: list<DataRef>; } interface Archive { find(): optional<DataRef>; load(): Result<DataRef, Failure>; echo(page: optional<Page>): list<DataRef>; } interface Loader { async fetch(): DataRef; async measure(data: DataRef, cancellation: CancellationToken): uint64; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    archive = next(interface for interface in plan.interfaces if interface.cpp_name == "Archive")

    assert [operation.result.c_name for operation in archive.operations] == ["demo_optional_data_ref", "demo_result_8_data_ref_failure", "demo_list_data_ref"]
    assert all(operation.result.captures_buffers for operation in archive.operations) and plan.uses_buffers
    assert "polyglue_data_retain(arg1, &retained1)" in header and "polyglue_data_clear(&arguments->arg1);" in header
    assert "demo_loader_fetch_result_destroy" in header and "(void)cursor;" in header


def test_nested_collections_and_optional_elements_order_their_element_layouts(tmp_path):
    source = "record Board { scores: list<optional<int32>>; rounds: list<list<int32>>; teams: list<list<Player>>; best: optional<Player>; } record Player { name: string; } interface League { grid(): list<list<int32>>; }"
    plan = Compiler.from_file(project(tmp_path / "cpp", source)).validate("cpp")
    names = [layout.type.c_name if hasattr(layout, "fields") else layout.c_name for layout in plan.value_layouts]
    board = next(record for record in plan.records if record.type.c_name == "demo_board")

    assert [field.type.c_name for field in board.fields] == ["demo_list_optional_int32", "demo_list_list_int32", "demo_list_list_player", "demo_optional_player"]
    assert names.index("demo_optional_int32") < names.index("demo_list_optional_int32") and names.index("demo_player") < names.index("demo_list_player") < names.index("demo_list_list_player") < names.index("demo_board")
    assert board.fields[2].type.record_element.record_element.owned_name == "demo_player_owned" and board.fields[3].type.optional_payload.owned_name == "demo_player_owned"

    Compiler.from_file(project(tmp_path / "wasm", "interface League { grid(): list<list<int32>>; }")).validate("wasm")


def test_sets_and_maps_lower_distinct_key_arrays(tmp_path):
    source = "enum Mode { On = 1 } record Item { tags: set<string>; } record Stock { counts: map<string, int32>; items: map<uint64, Item>; modes: set<Mode>; } interface Inventory { group(names: set<bool>): map<Mode, list<string>>; }"
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    stock = next(record for record in plan.records if record.type.c_name == "demo_stock")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [field.type.c_name for field in stock.fields] == ["demo_map_6_string_int32", "demo_map_6_uint64_item", "demo_set_mode"]
    assert stock.fields[1].type.map_value.owned_name == "demo_item_owned" and not stock.fields[2].type.record
    assert [field.name for field in inventory["demo_map_6_string_int32_owned_entry"].layouts[0].fields] == ["key", "value"] and inventory["demo_set_bool"].kind == "set"
    assert {layout.c_name for layout in plan.keyed} == {"demo_set_string", "demo_map_6_string_int32", "demo_map_6_uint64_item", "demo_set_mode", "demo_set_bool", "demo_map_4_mode_list_string"}


# C and C++ maps hold callbacks that their reader owns, and every position a managed target lowers rejects them.
@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("callback Done(): void; interface Inventory { run(values: map<int32, Done>): void; }", "kotlin", "Map values with callbacks are not implemented"),
        ("callback Done(): void; interface Inventory { runs(): optional<map<int32, Done>>; }", "swift", "Map values with callbacks are not implemented"),
        ("callback Done(): void; variant Plan { Runs: map<int32, Done>; }", "wasm", "Map values with callbacks are not implemented"),
        ("interface Inventory { run(values: map<int32, CancellationToken>): void; }", "cpp", "Map values with cancellation tokens or streams are not implemented"),
    ],
)
def test_sets_and_maps_reject_unsupported_keys_values_and_targets(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_streams_carry_owned_elements_as_snapshots(tmp_path):
    source = "record Post { title: string; tags: list<string>; } interface Feed { titles(): Stream<string>; posts(): Stream<Post>; batches(): Stream<list<int32>>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [stream.stream for stream in plan.streams] == ["demo_stream_string", "demo_stream_post", "demo_stream_list_int32"]
    assert [field.name for field in inventory["demo_stream_post_event"].layouts[0].fields] == ["kind", "status", "value", "item"] and inventory["demo_stream_post_event"].ownership == "owned"
    assert "demo_list_int32" in {item.c_name for item in plan.arrays}


def test_async_operations_retain_direct_interface_references(tmp_path):
    source = "interface Agent { name(): int32; } interface Broker { async hire(): Agent; async introduce(agent: Agent): int32; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    compiler.generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert "polyglue_provider_retain(arg1, &retained1)" in header and "polyglue_provider_clear(&arguments->arg1);" in header
    assert "demo_broker_hire_result_destroy" in header and "status = polyglue_provider_retain(result, &retained);" in header
    assert "const ::polyglue::detail::ContextReference scope(ticket);" in cpp and "::polyglue::detail::ProviderScope providers(storedContext.token());" in cpp


# An async start retains a callback argument until execution ends.
def test_async_operations_take_callbacks_except_on_dart(tmp_path):
    source = "callback Done(): void; interface Broker { async run(done: Done): void; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "callback", source))
    compiler.generate("swift", output)
    swift = (output / "demo.swift").read_text(encoding="utf-8")
    compiler.generate("wasm", tmp_path / "wasm")
    script = (tmp_path / "wasm" / "demo.mjs").read_text(encoding="utf-8")

    # A JavaScript implementation holds the callback until its promise settles, so the dispatch releases it with what the exchange holds.
    assert "const polyglueArgument1 = polyglueHoldDone(polyglueExchange, input, 0);" in script and "}, polyglueExchange.lent);" in script

    # The operation outlives the call that starts it, so the Swift closure escapes and the callback is lent until the operation completes.
    assert "done polyglueArg1: @escaping @Sendable () throws -> Swift.Void) async throws" in swift
    assert "let polyglueLent1 = try polyglue_swift_lend_demo_done(polyglue_swift_demo_done_Closure(polyglueArg1))" in swift

    with pytest.raises(SemanticError, match="Async operations pass interface references without callbacks"):
        Compiler.from_file(project(tmp_path / "managed", source)).validate("dart")


def test_values_hold_callbacks_that_their_reader_retains_in_c_and_cpp(tmp_path):
    source = "callback Step(index: int32): int32; record Job { step: Step; later: optional<Step>; } interface Maker { run(job: Job): int32; steps(count: int32): list<Step>; }"
    output = tmp_path / "generated"
    Compiler.from_file(project(tmp_path, source)).generate("cpp", output)
    header = next(output.glob("*.hpp")).read_text(encoding="utf-8")

    # A record names the callback it holds, so the alias comes first, and a value read from native code retains its callbacks.
    assert header.index("using Step = ::std::function<int32_t(int32_t)>;") < header.index("struct Job {")
    assert "Bridge<demo_step_table>::fromOwner(value.step, true)" in header
    assert "Bridge<demo_step_table>::fromOwner(value.items[index], true)" in header


@pytest.mark.parametrize(
    ("target", "expected"),
    [
        ("kotlin", ("StepBinding.read(words, offset + 0, polyglueExchange)", "StepBinding.write(value.`step`, polyglueExchange)")),
        ("java", ("StepBinding.read(words, offset + 0, polyglueExchange)", "StepBinding.write(value.step(), polyglueExchange)")),
        ("swift", ("public let step: @Sendable (Swift.Int32) throws -> Swift.Int32", "polyglue_swift_retained_demo_step(value.step)", "polyglueRetained(value.later)")),
        ("python", ("polyglue_receive_demo_step((polyglue_token(words, offset + 0) if owned else polyglue_retained(polyglue_token(words, offset + 0))), True)",)),
        ("csharp", ("StepBinding.Decode(words, offset + 0, retain)", "StepBinding.Encode(value.Step, call, words, offset + 0)")),
        ("objc", ("ObjcCallback<demo_step_table>::wrap(value.step, true)", "@property (nonatomic, readonly, copy) DemoStep step;")),
        ("dart", ("exchange.implementation ? polyglueReadStep(exchange, words, offset + 0, true) : polyglueAdoptStep(exchange, words, offset + 0)", "exchange.implementation ? polyglueTransferStep(exchange, value.step, words, offset + 0) : polyglueWriteStep(exchange, value.step, words, offset + 0)")),
        ("wasm", ("exchange.implementation ? polyglueReceiveStep(exchange, words, offset + 0, true) : polyglueAdoptStep(exchange.bridge, words, offset + 0)", 'requireFunction(polyglueField1, "Step")')),
    ],
)
def test_a_value_hands_its_callbacks_to_its_reader_on_every_target(tmp_path, target, expected):
    source = "callback Step(index: int32): int32; record Job { step: Step; later: optional<Step>; } interface Maker +cpp +kotlin +java +swift +python +csharp +objc +dart +js { run(job: Job): int32; job(): Job; }"
    output = tmp_path / "generated"
    Compiler.from_file(project(tmp_path, source)).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in output.rglob("*") if path.is_file() and path.suffix not in {".png", ".a"})

    # A caller adopts the callbacks a returned value holds and lends its own for the call, and an implementation retains the ones it receives and transfers the ones it returns.
    assert all(snippet in generated for snippet in expected)


@pytest.mark.parametrize("operation", ["async make(): Step;", 'async name(@ownership("one-shot") step: Step): void;', "async load(step: optional<Step>): void;", "async steps(): list<Step>;", "async pack(crate: optional<Crate>): void;"])
def test_async_operations_hold_every_callback_position_except_on_dart(tmp_path, operation):
    compiler = Compiler.from_file(project(tmp_path, f"callback Step(): void; record Box {{ step: Step; }} record Crate {{ boxes: list<Box>; }} interface Maker +cpp {{ {operation} }}"))

    for target in ("cpp", "csharp", "java", "kotlin", "objc", "python", "swift", "wasm"):
        compiler.validate(target)

    with pytest.raises(SemanticError, match="Async operations pass interface references without callbacks"):
        compiler.validate("dart")


# JavaScript settles after its dispatch returns, when the one-shot lease the start passed has ended, so only a C or C++ implementation takes a one-shot callback in an async operation.
def test_a_javascript_implementation_takes_no_one_shot_callback_in_an_async_operation(tmp_path):
    with pytest.raises(SemanticError, match="A one-shot callback crosses only async operations that C or C"):
        Compiler.from_file(project(tmp_path, 'callback Step(): void; interface Maker +js { async name(@ownership("one-shot") step: Step): void; }')).validate("wasm")


def test_an_async_start_leases_a_one_shot_callback_until_execution_ends(tmp_path):
    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", 'callback Step(): void; interface Maker { async name(@ownership("one-shot") step: Step): void; }')).generate("c", output)
    header = (output / "demo.h").read_text(encoding="utf-8")

    # The provider receives a one-shot lease of the retained owner, so a second call fails, and execution end revokes it before releasing the owner.
    assert "polyglue_provider_lease(retained1, POLYGLUE_LEASE_ONE_SHOT, &lease1)" in header
    assert ", arguments->lease1);" in header
    assert header.index("(void)polyglue_provider_revoke(arguments->lease1);") < header.index("polyglue_provider_clear(&arguments->arg1);")


def test_async_values_hold_the_interface_references_inside_them_in_c_and_cpp(tmp_path):
    source = "interface Agent { name(): int32; } record Team { lead: Agent; } interface Crew { async gather(agents: list<Agent>, team: Team): optional<Agent>; }"
    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("c", output)
    header = (output / "demo.h").read_text(encoding="utf-8")

    # The start retains each captured reference in place and the destroy releases them, and a failed hold also releases the earlier arguments.
    assert "const polyglue_status holdStatus2 = polyglue_private_hold_demo_team(&arguments->arg2, &held2);" in header
    assert "        polyglue_private_drop_demo_team(&arguments->arg2, &held2);\n        uint64_t unwound1 = UINT64_MAX;\n        polyglue_private_drop_demo_list_agent(&arguments->arg1, &unwound1);\n        free(arguments);" in header
    assert "    polyglue_private_drop_demo_list_agent(&arguments->arg1, &remaining1);" in header
    assert "polyglue_private_hold_demo_optional_agent(data, &held);" in header and "payload = {data, demo_crew_gather_held_destroy};" in header


def test_async_streams_move_sources_and_retain_reference_items(tmp_path):
    source = "interface Broker { name(): int32; } interface Ticker { async quotes(): Stream<int32>; snapshots(): Stream<DataRef>; brokers(): Stream<Broker>; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert plan.uses_buffers and "demo_ticker_quotes_result_destroy" in header and "*(polyglue_token *)(uintptr_t)delivery.data = moved;" in header
    assert "polyglue_data_retain(value, &*data)" in header and "polyglue_provider_retain(value, &*data)" in header
    assert "const ::polyglue::detail::ContextReference scope(producer);" in cpp


def test_service_keys_use_the_logical_interface_identity(tmp_path):
    source = '@cpp.name("Sensor") @c.name("probe") interface Device { name(): int32; } interface Loader { async load(): int32; }'
    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "demo.h").read_text(encoding="utf-8")
    cpp = (output / "demo.hpp").read_text(encoding="utf-8")

    assert 'identity[] = "demo.Device";' in header and 'identity[] = "demo.Loader";' in header
    assert "struct ServiceTraits<::demo::Sensor>" in cpp and "using Implementation = ::demo::Loader::Provider;" in cpp
    assert "return demo_loader_service_key();" in cpp


# A record that holds a capability at any depth, even through a recursive list, keeps capability identity, so only value records get structural equality.
def test_only_records_without_capabilities_get_cpp_equality(tmp_path):
    source = "interface Painter { paint(): void; } record Point { x: float64; } record Canvas { painter: optional<Painter>; } record Node { children: list<Node>; painter: Painter; } record Frame { data: DataRef; }"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", tmp_path / "cpp")
    cpp = (tmp_path / "cpp" / "demo.hpp").read_text(encoding="utf-8")

    assert "#include <polyglue/value-equality.hpp>" in cpp
    assert "friend bool operator==(const Point& left, const Point& right) noexcept {\n        return ::polyglue::ValueEquality::same(left.x, right.x);" in cpp
    assert "operator==(const Canvas&" not in cpp
    assert "operator==(const Node&" not in cpp
    assert "operator==(const Frame&" not in cpp
