import json
from hashlib import sha256
from pathlib import Path

import pytest
from filelock import FileLock

from polyglue import generated_output
from polyglue.abi_inventory import AbiInventory
from polyglue.cli import main
from polyglue.compiler import Compiler
from polyglue.native_lowering import lower_native
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config
from polyglue.source_span import SourceSpan

SOURCE = """
record Outer { item: Inner; }
record Inner { account_id: uint64; }
interface Store { load(input: Outer, count: int16): Outer; reset(): void; }
"""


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

    assert compiler.generate("c", left) == ("polyglue-native.h", "polyglue-abi.json")
    assert compiler.generate("cpp", right) == ("polyglue-native.h", "polyglue-abi.json", "polyglue-native.hpp")

    header = (left / "polyglue-native.h").read_bytes()
    assert header == (right / "polyglue-native.h").read_bytes()
    assert b"uint64_t accountId;" in header
    assert header.index(b"struct polyglue_demo_value_inner") < header.index(b"struct polyglue_demo_value_outer")
    assert b"polyglue_demo_value_outer arg1, int16_t arg2" in header

    cpp = (right / "polyglue-native.hpp").read_bytes()
    assert b"uint64_t accountId;" in cpp
    assert b"virtual Outer load(Outer input, int16_t count)" in cpp
    assert b"virtual void reset()" in cpp

    manifest = json.loads((right / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert manifest["files"]["polyglue-native.h"] == sha256(header).hexdigest()
    assert manifest["files"]["polyglue-native.hpp"] == sha256(cpp).hexdigest()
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
    assert (custom / "polyglue-native.h").read_bytes() == (tmp_path / "original/polyglue-native.h").read_bytes()
    header = (custom / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "namespace app::std {" in header
    assert "::app::std::Outer" in header
    assert "::std::unique_ptr" in header

    assert "kotlin/polyglue/generated/demo/Store.kt" in compiler.generate("kotlin", tmp_path / "kotlin")


def test_c_async_operation_identity_and_target_selection(tmp_path):
    source = "record Value { count: int32; } interface Store { async load(input: Value): Value; async reset(): void; loadComplete(): int32; }"
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("c")
    load, reset, load_complete = plan.interfaces[0].operations
    assert len({load.async_contract, reset.async_contract, load_complete.async_contract}) == 3
    assert load_complete.async_contract is None
    output = tmp_path / "generated"
    compiler.generate("c", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    assert "polyglue_demo_async_store_load_take(polyglue_token operation, polyglue_demo_value_value *result)" in header
    assert "polyglue_demo_async_store_load_observing(polyglue_token context, polyglue_token owner, polyglue_token cancellation, polyglue_demo_value_value arg1, polyglue_token *operation)" in header
    assert "polyglue_demo_async_store_reset_complete(polyglue_token completion)" in header
    assert "polyglue_demo_call_store_load_complete(polyglue_token owner, int32_t *result)" in header
    assert "polyglue_demo_async_store_reset_destroy" not in header
    cpp_output = tmp_path / "generated-cpp"
    compiler.generate("cpp", cpp_output)
    assert (cpp_output / "polyglue-native.h").read_text(encoding="utf-8") == header
    cpp_header = (cpp_output / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "::polyglue::Future<::demo::Value> load(::demo::Value input)" in cpp_header
    assert "virtual void load(::demo::Value input, ::polyglue::Completion<::demo::Value>)" in cpp_header
    assert "::polyglue::detail::AsyncAbi::start<::demo::Value>(start, take)" in cpp_header and "connect(" not in cpp_header

    for target in ("objc", "wasm"):
        with pytest.raises(SemanticError, match="Async operations"):
            compiler.validate(target)


@pytest.mark.parametrize("declarations", ["record Value { enabled: bool; } record Container { value: Value; }", "interface Store { test(): bool; }", "interface Store { test(enabled: bool): void; }"])
def test_boolean_positions_use_native_target_types(tmp_path, declarations):
    compiler = Compiler.from_file(project(tmp_path, declarations))
    output = tmp_path / "generated"
    compiler.generate("cpp", output)
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "bool " in cpp

    for target, extension, spelling in (("dart", ".dart", "bool "), ("kotlin", ".kt", "kotlin.Boolean"), ("objc", ".h", "BOOL"), ("swift", ".swift", "Swift.Bool"), ("wasm", ".mts", "boolean")):
        bundle = tmp_path / target
        generated = compiler.generate(target, bundle)
        sources = [(bundle / name).read_text(encoding="utf-8") for name in generated if name.endswith(extension) and name != "polyglue-native.h"]
        assert any(spelling in source for source in sources)


def test_floating_types_are_lowered_in_all_existing_profiles(tmp_path):
    source = "record Measurement { ratio: float32; precision: float64; } interface Store { recordValue(input: Measurement): Measurement; scalar(narrow: float32): float64; }"
    compiler = Compiler.from_file(project(tmp_path, source))

    for target in ("c", "cpp", "dart", "kotlin", "objc", "swift", "wasm"):
        bundle = tmp_path / target
        compiler.generate(target, bundle)
        header = (bundle / "polyglue-native.h").read_text(encoding="utf-8")
        assert "float ratio;" in header and "double precision;" in header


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
    header = (destination / "polyglue-native.h").read_text(encoding="utf-8")
    assert "typedef int32_t polyglue_demo_enum_state;" in header
    assert "typedef uint32_t polyglue_demo_flags_rights;" in header
    assert "POLYGLUE_DEMO_ENUM_STATE_DEFAULT ((polyglue_demo_enum_state)-2147483648LL)" in header
    cpp = (destination / "polyglue-native.hpp").read_text(encoding="utf-8")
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
    assert json.loads(capsys.readouterr().out) == {"outputs": [{"module": "demo", "target": "c", "output": str(destination), "files": ["polyglue-native.h", "polyglue-abi.json"]}]}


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
    assert capsys.readouterr().out == f"Generated 2 c files for demo in {tmp_path / 'build/native/c'}.\nGenerated 3 cpp files for demo in {tmp_path / 'generated/cpp'}.\n"
    assert "struct app_demo_value_outer" in (tmp_path / "build/native/c/polyglue-native.h").read_text(encoding="utf-8")
    assert (tmp_path / "generated/cpp/polyglue-native.hpp").is_file()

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
        ("record Box<T> { item: T; } record Holder { box: Box<DataRef>; }", "NATIVE_UNSUPPORTED"),
        ("record Value { data: bytes = []; }", "NATIVE_UNSUPPORTED"),
        ("@other record Value { id: int32; }", "ANNOTATION_UNKNOWN"),
        ("record Value { items: list<date>; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(): void; interface Service { load(done: optional<Done>): void; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(): void; enum Failure { Missing = 1 } interface Service { load(): Result<Done, Failure>; }", "NATIVE_UNSUPPORTED"),
        ("interface Session { async share(other: optional<Service>): int32; } interface Service { id(): int32; }", "NATIVE_UNSUPPORTED"),
        ("interface Session { async load(): int32; } interface Service { open(): Session; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(): void; interface Service { load(items: list<Done>): void; }", "NATIVE_UNSUPPORTED"),
        ("async callback Done(): void; interface Service { run(done: Done): void; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(): void; record Holder { done: Done; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(): void; interface Service { make(): Done; }", "NATIVE_UNSUPPORTED"),
        ("callback Done(service: Service): void; interface Service { run(done: Done): void; }", "NATIVE_UNSUPPORTED"),
        ('callback Done(): void; interface Service { run(@ownership("borrowed") done: Done): void; }', "ANNOTATION_ARGUMENTS"),
        ("callback Done(): void; interface Service { run(@ownership(1) done: Done): void; }", "ANNOTATION_ARGUMENTS"),
        ('callback Done(): void; interface Service { run(@thread("main") done: Done): void; }', "ANNOTATION_PLACEMENT"),
        ('callback Done(): void; interface Service { run(@ownership("retained") @ownership("retained") done: Done): void; }', "ANNOTATION_DUPLICATE"),
        ('interface Service { run(@ownership("retained") count: int32): void; }', "NATIVE_UNSUPPORTED"),
        ("interface Service { static load(): int32; loadData(): int32; }", "STATIC_WITHOUT_NATIVE"),
        ("interface Service +kotlin +swift { static load(): int32; loadData(): int32; }", "STATIC_WITHOUT_NATIVE"),
        ("interface Service +cpp { static async load(): int32; loadData(): int32; }", "NATIVE_UNSUPPORTED"),
        ("interface Service +java { loadData(): int32; }", "UNKNOWN_IMPLEMENTATION"),
        ("interface Service +cpp +kotlin +cpp { loadData(): int32; }", "DUPLICATE_IMPLEMENTATION"),
        ("record ServiceStatics { id: int32; } interface Service +cpp { static load(): int32; loadData(): int32; }", "NATIVE_NAME_COLLISION"),
        ("interface Parent { async id(): int32; } interface Child : Parent {}", "NATIVE_UNSUPPORTED"),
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


@pytest.mark.parametrize("declarations", ["record Item { text: string; }", "interface Service { read(): bytes; }", "interface Service { write(data: bytes): void; }"])
def test_synchronous_values_share_the_c_header_across_targets(tmp_path, declarations):
    compiler = Compiler.from_file(project(tmp_path, declarations))
    compiler.generate("c", tmp_path / "c")
    header = (tmp_path / "c" / "polyglue-native.h").read_bytes()

    for target in ("cpp", "dart", "kotlin", "objc", "swift", "wasm"):
        compiler.generate(target, tmp_path / target)
        assert (tmp_path / target / "polyglue-native.h").read_bytes() == header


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
    baseline = (tmp_path / "c/polyglue-native.h").read_bytes()

    for target in ("cpp", "dart", "objc", "swift", "kotlin", "wasm"):
        compiler.generate(target, tmp_path / target)
        assert (tmp_path / target / "polyglue-native.h").read_bytes() == baseline

    cpp = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")
    assert 'initialLabel = ::std::string("\\x00\\xf0\\x9f\\x92\\xa1\\x22\\x24", 7)' in cpp
    assert "initialSignedMin = INT64_MIN" in cpp
    assert "initialMaximum = UINT64_C(18446744073709551615)" in cpp
    assert "initialNegativeZero = -0x0.0p+0f" in cpp
    assert "initialAttachment = ::std::nullopt" in cpp

    swift = (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")
    assert r'Swift.String? = "\u{0}\u{1f4a1}\u{22}\u{24}"' in swift
    assert "Swift.Float(bitPattern: 2147483648)" in swift
    assert "Swift.Double(bitPattern: 1)" in swift
    assert "Mode = Mode.Ready" in swift
    assert "Swift.Int32)" in swift

    kotlin = (tmp_path / "kotlin/kotlin/polyglue/generated/demo/Settings.kt").read_text(encoding="utf-8")
    assert r'kotlin.String? = "\u0000\ud83d\udca1\u0022\u0024"' in kotlin
    assert "kotlin.Long.MIN_VALUE" in kotlin
    assert "kotlin.Boolean = false," in kotlin
    assert "kotlin.Float.fromBits(0x80000000u.toInt())" in kotlin
    assert "kotlin.Double.fromBits(0x0000000000000001uL.toLong())" in kotlin
    assert "Rights? = Rights." in kotlin
    assert "val `account`: kotlin.Int," in kotlin

    wasm = (tmp_path / "wasm/polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert r'options.label : "\u0000\ud83d\udca1\"$"' in wasm
    assert "options.maximum : 18446744073709551615n" in wasm
    assert "options.negativeZero : -0.0" in wasm
    assert "options.tiny : 5e-324" in wasm
    assert "options.mode : 4" in wasm
    assert "options.rights : 2147483648" in wasm

    dart = (tmp_path / "dart/dart/lib/src/polyglue_demo_value_settings.dart").read_text(encoding="utf-8")
    assert r'String? label = "\u0000\ud83d\udca1\"\$"' in dart
    assert "FieldValue<BigInt> maximum = _polyglueFields.omittedFieldValue" in dart
    assert "BigInt.parse('18446744073709551615')" in dart
    assert "double negativeZero = -0.0" in dart
    assert "this.mode = Mode.Ready" in dart
    assert "Rights? rights = Rights.High" in dart
    assert "Uint8List? attachment = null" in dart
    assert "show FieldValue" in (tmp_path / "dart/dart/lib/polyglue.dart").read_text(encoding="utf-8")

    objc = (tmp_path / "objc/objc/polyglue-demo-value-settings.mm").read_text(encoding="utf-8")
    assert 'initWithBytes:"\\x00\\xf0\\x9f\\x92\\xa1\\x22\\x24" length:7' in objc
    assert "options.enabled = NO;" in objc
    assert "options.debugEnabled = @(YES);" in objc
    assert "options.maximum = UINT64_C(18446744073709551615);" in objc
    assert "options.negativeZero = -0x0.0p+0f;" in objc
    assert "options.mode = static_cast<PolyGlueDemoMode>(4);" in objc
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
    header = (tmp_path / "cpp/polyglue-native.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")
    swift = (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")
    kotlin = tmp_path / "kotlin/kotlin/polyglue/generated/demo"

    assert header == (tmp_path / "c/polyglue-native.h").read_text(encoding="utf-8")
    assert header == (tmp_path / "swift/polyglue-native.h").read_text(encoding="utf-8")
    assert header == (tmp_path / "kotlin/polyglue-native.h").read_text(encoding="utf-8")
    assert header == (tmp_path / "dart/polyglue-native.h").read_text(encoding="utf-8")
    assert "typedef struct polyglue_demo_array_float64 {\n    const double *data;" in header
    assert "typedef struct polyglue_demo_array_uint16 {\n    const uint16_t *data;" in header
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
    assert "PolyGlueArray.read(owner, kind: POLYGLUE_SCALAR_F64)" in swift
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
    bridge = (tmp_path / "kotlin/polyglue-kotlin.cpp").read_text(encoding="utf-8")
    assert "readScalarArray<double>" in bridge
    assert "writeScalarArray<uint16_t>" in bridge

    dart = tmp_path / "dart/dart/lib/src"
    model = (dart / "polyglue_demo_value_value.dart").read_text(encoding="utf-8")
    assert "Float32List.fromList([-0.0, 1.5])" in model
    assert "List<bool>.of([true, false])" in model
    assert "List<BigInt>.of([BigInt.parse('18446744073709551615')])" in model
    assert "sameResultValue(samples, other.samples)" in model
    assert "_polyglueArray.uint64Array.snapshot(_polyglueValue)" in model
    interface = (dart / "polyglue_demo_interface_store.dart").read_text(encoding="utf-8")
    assert "Result<List<BigInt>, Float64List?> read(Value value);" in interface
    assert "Future<Uint16List> convert(Float64List input);" in interface
    dart_bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "references->copyArray<double>" in dart_bridge


def test_lists_share_a_c_contract_and_preserve_cpp_ownership(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")
    c = (tmp_path / "c/polyglue-native.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")

    assert c == (tmp_path / "cpp/polyglue-native.h").read_text(encoding="utf-8")
    assert "typedef struct polyglue_lists_list_string" in c
    assert "typedef struct polyglue_lists_list_bytes" in c
    assert "polyglue_list_measure(POLYGLUE_LIST_UTF8," in c
    assert "polyglue_list_capture(polyglue_private_view_polyglue_lists_list_string" in c
    assert "polyglue_list_copy(scope, POLYGLUE_LIST_BYTES," in c
    assert "polyglue_array_measure(POLYGLUE_LIST_BOOL," in c
    assert "polyglue_array_copy(scope, POLYGLUE_LIST_U64," in c
    assert "typedef struct polyglue_lists_list_float32" in c
    assert "typedef struct polyglue_lists_array_float32" in c
    assert "virtual ::std::vector<::std::string> names(::std::vector<::std::string> input)" in cpp
    assert "::std::vector<::std::string>{::std::string" in cpp
    assert "::polyglue::detail::ListValue::copy<::std::vector<::std::uint8_t>>" in cpp
    assert "::polyglue::detail::ScalarArray::copy<bool, true>" in cpp
    assert "::std::vector<bool> choices;" in cpp
    assert "Conversion<polyglue_lists_optional_array_float32>::toNative" in cpp
    assert "Conversion<polyglue_lists_optional_list_float32>::toNative" in cpp
    assert "Conversion<polyglue_lists_value_batch>::toNative((*value), listValues)" in cpp

    swift_output = tmp_path / "swift"
    compiler.generate("swift", swift_output)

    assert c == (swift_output / "polyglue-native.h").read_text(encoding="utf-8")
    swift = (swift_output / "polyglue-native.swift").read_text(encoding="utf-8")
    assert "Swift.Array<Swift.String>" in swift
    assert "Swift.Array<Foundation.Data>?" in swift
    assert "PolyGlueList.copy(polyglue_private_view_polyglue_lists_list_string(value), kind: POLYGLUE_LIST_UTF8" in swift
    assert "PolyGlueList.read(owner, kind: POLYGLUE_LIST_BYTES)" in swift
    assert "let status = try PolyGlueValue.withView(polyglueArg1)" in swift
    assert "try polyglueWithNative(polyglueArg2)" in swift


def test_scalar_only_lists_preserve_boolean_capture_and_foundation_boxing(tmp_path):
    source = "interface Probe { bits(input: list<bool>): list<bool>; }"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    output = tmp_path / "cpp"
    compiler.generate("cpp", output)

    assert "#include <polyglue/list-value.hpp>" in (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    objc = tmp_path / "objc"
    compiler.generate("objc", objc)
    assert (objc / "polyglue-native.h").read_bytes() == (output / "polyglue-native.h").read_bytes()
    header = (objc / "objc/polyglue-demo-interface-probe.h").read_text(encoding="utf-8")
    assert "NSArray<NSNumber *> *)bits:(NSArray<NSNumber *> *)" in header
    assert not (objc / "objc/polyglue-demo-list-bool.h").exists()


def test_native_nominal_lists_check_elements_and_specialize_the_contract(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/nominal"
    compiler = Compiler.from_file(fixture / "module.yaml")
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")

    native = (tmp_path / "c/polyglue-native.h").read_text(encoding="utf-8")
    assert native == (tmp_path / "cpp/polyglue-native.h").read_text(encoding="utf-8")
    assert "const polyglue_nominal_lists_enum_mode *data;" in native
    assert "polyglue_private_valid_polyglue_nominal_lists_flags_access(value.data[index])" in native
    cpp = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")
    assert "::std::vector<Mode> modes;" in cpp
    assert "::std::optional<::std::vector<Access>> grants;" in cpp
    assert "::std::vector<Mode>{static_cast<Mode>(-7), static_cast<Mode>(5), static_cast<Mode>(-7)}" in cpp
    assert "listValues.viewNominal<polyglue_nominal_lists_flags_access>" in cpp

    with pytest.raises(SemanticError, match=r"Enum and flags lists currently require the C or C\+\+ target"):
        compiler.validate("swift")

    source = "enum Mode { Ready = 7 } interface Service { run(input: list<Mode>): list<Mode>; }"
    previous = Compiler.from_file(project(tmp_path / "previous", source)).validate("c")
    updated = Compiler.from_file(project(tmp_path / "updated", source.replace("Ready = 7", "Ready = 8"))).validate("c")
    assert previous.interfaces[0].contract != updated.interfaces[0].contract

    record_source = "record Entry { count: int32; } interface Service { run(input: list<Entry>): list<Entry>; }"
    with pytest.raises(SemanticError, match="Lists of records currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path / "record", record_source)).validate("swift")

    constant_source = "private const Pairs: list<list<int32>> = [[1]]; interface Service { run(): void; }"
    with pytest.raises(SemanticError, match="Expected a public record, variant, interface, callback, enum or flags declaration"):
        Compiler.from_file(project(tmp_path / "nested", constant_source)).validate("c")

    set_source = "private const Numbers: set<int32> = [1]; interface Service { run(): void; }"
    with pytest.raises(SemanticError, match="Expected a public record, variant, interface, callback, enum or flags declaration"):
        Compiler.from_file(project(tmp_path / "set", set_source)).validate("c")


def test_objc_value_lists_use_foundation_types_and_scoped_native_storage(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/apple/objc/optional/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "objc"
    compiler.generate("objc", output)

    assert (output / "polyglue-native.h").read_bytes() == (tmp_path / "cpp/polyglue-native.h").read_bytes()
    sources = output / "objc"
    header = (sources / "polyglue-objc-options-value-batch.h").read_text(encoding="utf-8")
    assert "NSArray<NSString *> *names" in header
    assert "NSArray<NSData *> *blobs" in header
    model = (sources / "polyglue-objc-options-value-batch.mm").read_text(encoding="utf-8")
    assert "snapshotList<NSData, polyglue::ObjcValues::bytes>" in model
    assert "options.names = @[" in model
    internal = (sources / "records-private.h").read_text(encoding="utf-8")
    assert "decodeList<NSString, polyglue::ObjcValues::text>" in internal
    assert "capture.captureList<NSData>(value)" in internal
    numeric = (sources / "polyglue-objc-options-value-numeric-lists.mm").read_text(encoding="utf-8")
    assert "options.switches = @[@YES, @NO, @YES];" in numeric
    assert "polyglue::ObjcScalarLists::equalFloats<float>" in numeric
    assert "polyglue::ObjcScalarLists::hashFloats<double>" in numeric
    assert "read<uint64_t, false>(owner, POLYGLUE_LIST_U64)" in internal


def test_kotlin_lists_use_collection_types_and_jni_byte_transport(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-arrays/kotlin.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "kotlin"
    compiler.generate("kotlin", output)

    assert (output / "polyglue-native.h").read_bytes() == (tmp_path / "cpp/polyglue-native.h").read_bytes()
    package = output / "kotlin/polyglue/generated/arrays"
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
    bridge = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")
    assert "readScalarArray<uint64_t>(offset + 1, POLYGLUE_LIST_U64" in bridge
    assert "writeScalarArray<double>(0, POLYGLUE_LIST_F64" in bridge
    assert "references.readList(offset + 1, POLYGLUE_LIST_BYTES" in bridge
    assert "outputValues.writeList(0, POLYGLUE_LIST_UTF8" in bridge


def test_wasm_lists_keep_their_public_type_and_share_native_transport(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/wasm/optional/module.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "wasm"
    compiler.generate("wasm", output)

    assert (output / "polyglue-native.h").read_bytes() == (tmp_path / "cpp/polyglue-native.h").read_bytes()
    types = (output / "polyglue-wasm.d.mts").read_text(encoding="utf-8")
    assert "sequence(polyglueArg1: ReadonlyArray<bigint>): ReadonlyArray<bigint>;" in types
    assert "wide(polyglueArg1: BigUint64Array): BigUint64Array;" in types
    assert "readonly rates: ReadonlyArray<number> | null;" in types
    assert "texts(polyglueArg1: ReadonlyArray<string>): ReadonlyArray<string>;" in types
    assert "readonly blobs: ReadonlyArray<Uint8Array> | null;" in types
    js = (output / "polyglue-wasm.mjs").read_text(encoding="utf-8")
    assert "options.decisions : [true, false, true]" in js
    assert "options.digits : [18446744073709551615n, 9007199254740993n]" in js
    assert "return this.#rates === null ? null : this.#rates.slice();" in js
    assert "return this.#blobs === null ? null : this.#blobs.map((item) => new Uint8Array(item));" in js
    assert "inputValues.writeValueList(0, polyglueArg1, true, PolyGlueStatus.InvalidArgument)" in js
    assert "outputValues.readValueList(0, false)" in js
    assert 'inputValues.writeScalarList(0, polyglueArg1, "BigUint64Array", (item) => requireInteger(item, 64, false), PolyGlueStatus.InvalidArgument)' in js
    bridge = (output / "polyglue-wasm.cpp").read_text(encoding="utf-8")
    assert "inputValues->array<uint64_t>(0, POLYGLUE_LIST_U64, view)" in bridge
    assert "outputValues->copyArray<uint64_t>(0, POLYGLUE_LIST_U64, value)" in bridge
    assert "lists.read(0, POLYGLUE_LIST_UTF8, view)" in bridge
    assert "outputValues->copyList(0, POLYGLUE_LIST_BYTES, value)" in bridge


def test_dart_lists_use_native_types_in_records_calls_and_results(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-arrays/dart.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("cpp", tmp_path / "cpp")
    output = tmp_path / "dart"
    compiler.generate("dart", output)

    assert (output / "polyglue-native.h").read_bytes() == (tmp_path / "cpp/polyglue-native.h").read_bytes()
    sources = output / "dart/lib/src"
    model = (sources / "polyglue_arrays_value_list_packet.dart").read_text(encoding="utf-8")
    assert 'static final List<String> _polyglueDefaultNames = ["first", "", "first"];' in model
    assert "final List<Uint8List>? blobs;" in model
    assert "_polyglueArray.uint64List.snapshot(_polyglueValue)" in model
    assert "_polyglueList.byteList.snapshot(blobs)" in model
    api = (sources / "polyglue_arrays_interface_list_store.dart").read_text(encoding="utf-8")
    assert "List<int> numbers(List<int> input);" in api
    assert "Future<Result<ListPacket, List<Uint8List>>> transfer(String label, ListPacket? input);" in api
    source = (output / "polyglue-dart.cpp").read_text(encoding="utf-8")
    assert "polyglue::detail::ListViews lists(inputValues);" in source
    assert "references->packList(offset + 1, POLYGLUE_LIST_BYTES, " in source
    assert "outputValues->copyArray<uint8_t>(0, POLYGLUE_LIST_U8, value)" in source


def test_swift_scalar_lists_use_native_arrays_and_preserve_distinct_scalar_kinds(tmp_path):
    fixture = Path(__file__).resolve().parents[1] / "examples/native-lists/scalar-lists.yaml"
    compiler = Compiler.from_file(fixture)
    compiler.generate("c", tmp_path / "c")
    output = tmp_path / "swift"
    compiler.generate("swift", output)

    assert (output / "polyglue-native.h").read_bytes() == (tmp_path / "c/polyglue-native.h").read_bytes()
    swift = (output / "polyglue-native.swift").read_text(encoding="utf-8")
    assert "Swift.Array<Swift.UInt64>([18446744073709551615, 9007199254740993])" in swift
    assert "Swift.Array<Swift.Bool>([true, false, true])" in swift
    assert "public let readings: Swift.Array<Swift.Float>?" in swift
    assert "public let reference: Swift.ContiguousArray<Swift.Float>?" in swift
    assert "PolyGlueArray.copyList(polyglue_private_view_polyglue_scalar_lists_list_float32(value), kind: POLYGLUE_LIST_F32" in swift
    assert "PolyGlueArray.booleanList(polyglue_private_view_polyglue_scalar_lists_list_bool(value))" in swift
    assert "PolyGlueArray.read(owner, kind: POLYGLUE_LIST_BOOL)" in swift


@pytest.mark.parametrize("method", ["read(): bytes", "write(item: Outer): void"])
def test_async_value_generation_captures_arguments_and_materializes_results(tmp_path, method):
    source = f"record Outer {{ item: Inner; }} record Inner {{ text: string; }} interface Service {{ async {method}; }}"

    compiler = Compiler.from_file(project(tmp_path, source))
    compiler.generate("cpp", tmp_path / "generated")
    header = (tmp_path / "generated" / "polyglue-native.h").read_text(encoding="utf-8")

    if method.startswith("read"):
        assert "_take(polyglue_token operation, polyglue_token *result)" in header
    else:
        assert "polyglue_private_capture_polyglue_demo_value_outer(arg1, &cursor)" in header


def test_rejects_wrong_targets_empty_selection_and_ambiguous_module_choice(tmp_path):
    first = tmp_path / "first"
    config = project(first)
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("java")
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
    assert [(item.module, item.prefix, [(native_type.identity[-1], native_type.c_name) for native_type in item.types]) for item in plan.imports] == [(("domain",), "dom", [("Clock", "polyglue_token"), ("Role", "dom_enum_role"), ("User", "dom_value_user")])]
    assert plan.imports[0].types[0].interface == "dom_interface_clock"
    assert [record.type.c_name for record in plan.records] == ["polyglue_repository_value_account"]
    assert not lower_native(analysis, span, "cpp", ("domain",), c_prefixes).imports

    renamed = layered_project(tmp_path / "renamed", repository, "identity")
    analysis, manifests, _ = load_source_config(renamed)
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    renamed_plan = lower_native(analysis, span, "cpp", ("repository",), c_prefixes)
    assert [native_type.c_name for native_type in renamed_plan.imports[0].types] == ["polyglue_token", "identity_enum_role", "identity_value_user"]
    assert renamed_plan.interfaces[0].contract == plan.interfaces[0].contract

    compiler = Compiler.from_file(config)
    plain = Compiler.from_file(layered_project(tmp_path / "plain", "import domain.User; interface Users { find(id: uint64): User; }"))
    with pytest.raises(SemanticError, match="The module refers to: domain") as raised:
        plain.validate("kotlin", ("repository",))
    assert raised.value.code == "NATIVE_UNSUPPORTED"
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
    assert output[0] == f"Generated 2 c files for domain in {tmp_path / 'together/domain/generated/c'}."
    assert len(output) == 4
    assert main(["generate", "--config", str(together), "--target", "c", "--output", str(tmp_path / "out")]) == 1
    assert "MODULE_REQUIRED: Use a module YAML when --output is used" in capsys.readouterr().err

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
    header = root / "polyglue-native.h"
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
    header = root / "polyglue-native.h"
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
    header_name = "polyglue-native.h"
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
    assert (cpp / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    header = (cpp / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "::polyglue::Future<::polyglue::Result<::demo::Session, ::demo::Fault>> start()" in header
    assert "::polyglue::Result<void, ::demo::Fault> end()" in header
    assert "typedef struct polyglue_demo_result_13_value_session_enum_fault" in (cpp / "polyglue-native.h").read_text(encoding="utf-8")

    unsupported = Compiler.from_file(project(tmp_path / "managed", source.replace("async ", "")))

    with pytest.raises(SemanticError, match="Result operations"):
        unsupported.validate("objc")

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
    assert options["polyglue_demo_optional_value_reading"] == next(record.type for record in plan.records if record.type.cpp_name == "Reading")
    header = (c / "polyglue-native.h").read_bytes()
    assert header == (cpp / "polyglue-native.h").read_bytes() == (swift / "polyglue-native.h").read_bytes()
    assert header.index(b"typedef struct polyglue_demo_optional_string") < header.index(b"typedef struct polyglue_demo_value_reading")
    assert header.index(b"typedef struct polyglue_demo_value_reading") < header.index(b"typedef struct polyglue_demo_optional_value_reading")
    assert header.index(b"typedef struct polyglue_demo_optional_value_reading") < header.index(b"typedef struct polyglue_demo_value_filter")
    assert "public init(value polyglueField1: Reading? = nil)" in (swift / "polyglue-native.swift").read_text(encoding="utf-8")
    assert "::std::optional<Reading> value;" in (cpp / "polyglue-native.hpp").read_text(encoding="utf-8")

    with pytest.raises(SemanticError, match="Async operations currently require"):
        compiler.validate("objc")


def test_optional_record_operation_fingerprint_tracks_payload_layout(tmp_path):
    source = "record Reading { value: int32; } interface Service { async read(): optional<Reading>; }"
    original = Compiler.from_file(project(tmp_path / "original", source)).validate("c")
    changed = Compiler.from_file(project(tmp_path / "changed", source.replace("int32", "uint32"))).validate("c")
    assert original.optionals[0].c_name == changed.optionals[0].c_name
    assert original.interfaces[0].contract != changed.interfaces[0].contract
    assert original.interfaces[0].operations[0].async_contract != changed.interfaces[0].operations[0].async_contract


@pytest.mark.parametrize(
    ("declarations", "message"), [("record Badge { owner: Service; } interface Service { id(): int32; }", "Interface references currently require the C or C\\+\\+ target"), ("interface Service { relay(other: Service): int32; }", "An Objective-C implementation of Service cannot take or return interface references")]
)
def test_interface_references_require_a_native_target(tmp_path, declarations, message):
    compiler = Compiler.from_file(project(tmp_path, declarations))

    with pytest.raises(SemanticError, match=message):
        compiler.validate("objc")

    plan = compiler.validate("cpp")
    assert any(field.type.interface for record in plan.records for field in record.fields) or any(argument.type.interface for argument in plan.interfaces[0].operations[0].arguments)


def test_interface_references_lower_to_owned_provider_tickets_with_mutual_contracts(tmp_path):
    source = "record Badge { label: string; owner: Greeter; } interface Greeter { greet(name: string): string; peer(): Registry; } interface Registry { wrap(greeter: Greeter): Badge; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    greeter = plan.interfaces[0].operations[1].result
    badge = plan.records[0]

    assert (greeter.c_name, greeter.owned_name, greeter.interface) == ("polyglue_token", "polyglue_token", "polyglue_demo_interface_registry")
    assert badge.type.captures_providers and badge.type.owned_name == "polyglue_owned_polyglue_demo_value_badge"
    assert {item.identity for item in plan.fingerprints} == {("demo", "Badge"), ("demo", "Greeter"), ("demo", "Registry")}
    assert plan.interfaces[0].contract != plan.interfaces[1].contract


def test_callbacks_lower_to_invoke_tables_with_parameter_lifetimes(tmp_path):
    source = 'callback Progress(done: int64): bool; interface Downloader { run(progress: Progress): void; keep(@ownership("retained") progress: Progress): void; once(@ownership("one-shot") progress: Progress): void; }'
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("cpp")
    downloader, progress = plan.interfaces

    assert (progress.c_name, progress.callback, [operation.function for operation in progress.operations]) == ("polyglue_demo_callback_progress", True, ["polyglue_demo_call_progress_invoke"])
    assert [operation.arguments[0].type.lifetime for operation in downloader.operations] == ["scoped", "retained", "one-shot"]
    assert len({item.semantic for item in plan.fingerprints}) == 2

    with pytest.raises(SemanticError, match="Interface references currently require the C or C\\+\\+ target"):
        compiler.validate("kotlin")

    with pytest.raises(SemanticError, match="Callbacks currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path / "declared", "callback Progress(done: int64): bool; record Item { id: int32; }")).validate("kotlin")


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
    assert named.validate("c").records[0].type.cpp_name == "UserProfile" and (plan.constants[0].c_name, plan.constants[0].cpp_name) == ("POLYGLUE_DEMO_MAX_USERS", "kMaxUsers")
    assert [item.abi for item in plan.fingerprints] == [item.abi for item in plain.validate("cpp").fingerprints]
    assert all(left.public != right.public for left, right in zip(plan.fingerprints, plain.validate("cpp").fingerprints, strict=True))

    plain.generate("cpp", tmp_path / "plain-cpp")
    named.generate("cpp", tmp_path / "named-cpp")
    assert (tmp_path / "plain-cpp/polyglue-native.h").read_bytes() == (tmp_path / "named-cpp/polyglue-native.h").read_bytes()
    assert "virtual ::polyglue::Future<int32_t> LoadAllAsync()" in (tmp_path / "named-cpp/polyglue-native.hpp").read_text(encoding="utf-8")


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

    with pytest.raises(SemanticError, match="Name cannot be emitted as a public C\\+\\+ identifier: 9load") as raised:
        Compiler.from_file(config).validate("cpp")

    assert raised.value.code == "NATIVE_NAME"

    for text in ("naming: {methods: snake_case}\n", "targets: {swift: {naming: {methods: snake_case}}}\n"):
        config.write_text(original + text, encoding="utf-8")

        with pytest.raises(SemanticError, match="Unknown or unsupported"):
            Compiler.from_file(config).validate("cpp")


def test_include_prefix_publishes_umbrella_headers_under_include(tmp_path):
    config = project(tmp_path, SOURCE, "app.async_store")
    config.write_text(config.read_text(encoding="utf-8") + "targets:\n  c: {include_prefix: app/store}\n  cpp: {include_prefix: app/store}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)

    assert compiler.generate("c", tmp_path / "c") == ("include/app/store/async-store.h", "polyglue-abi.json")
    assert compiler.generate("cpp", tmp_path / "cpp") == ("include/app/store/async-store.h", "polyglue-abi.json", "include/app/store/async-store.hpp")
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

    assert "#include <app/domain/domain.h>\n" in header and "dom_value_user owner;" in header
    assert "typedef struct dom_value_user" not in header and "polyglue_private_check_dom_value_user(value.owner, total)" in header
    assert "#include <app/domain/domain.hpp>\n" in cpp and "::app::domain::User owner;" in cpp
    assert "::app::domain::detail::Conversion<dom_value_user>::toNative(value.owner)" in cpp and "::app::domain::detail::Bridge<dom_interface_clock_table>::fromOwner(" in cpp

    (root / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets:\n  c: {prefix: identity, include_prefix: core/identity}\n  cpp: {namespace: core::identity, include_prefix: core/identity}\n", encoding="utf-8")
    compiler.generate("cpp", tmp_path / "moved", module=("repository",))
    moved = (tmp_path / "moved/include/app/repository/repository.hpp").read_text(encoding="utf-8")
    assert "#include <core/identity/domain.h>\n" in (tmp_path / "moved/include/app/repository/repository.h").read_text(encoding="utf-8")
    assert "identity_value_user owner;" in (tmp_path / "moved/include/app/repository/repository.h").read_text(encoding="utf-8")
    assert "#include <core/identity/domain.hpp>\n" in moved and "::core::identity::User owner;" in moved


def test_diamond_dependencies_are_lowered_once_and_included_through_each_path(tmp_path):
    modules = {"base": ("record Id { value: uint64; }", []), "left": ("import base.Id; record Left { id: Id; }", ["base"]), "right": ("import base.Id; record Right { id: Id; }", ["base"]), "top": ("import left.Left; import right.Right; interface Join { pair(left: Left, right: Right): bool; }", ["left", "right"])}

    for name, (source, dependencies) in modules.items():
        project(tmp_path / name, source, name)
        edges = "".join(f"  {dependency}: {{path: ../{dependency}/module.yaml}}\n" for dependency in dependencies)
        (tmp_path / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n" + (f"dependencies:\n{edges}" if edges else "") + f"targets: {{c: {{include_prefix: app/{name}}}}}\n", encoding="utf-8")

    Compiler.from_file(tmp_path / "top/module.yaml").generate("c", tmp_path / "out")
    header = (tmp_path / "out/include/app/top/top.h").read_text(encoding="utf-8")

    assert "#include <app/left/left.h>\n#include <app/right/right.h>\n" in header
    assert "polyglue_left_value_left arg1, polyglue_right_value_right arg2" in header


def test_streams_lower_to_typed_helpers_for_supported_elements(tmp_path):
    source = "enum Unit { Celsius = 1 } record Reading { value: float64; unit: Unit; } interface Sensor { readings(): Stream<Reading>; ticks(): Stream<int64>; units(): Stream<Unit>; more(): Stream<int64>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert [stream.stream for stream in plan.streams] == ["polyglue_demo_stream_value_reading", "polyglue_demo_stream_int64", "polyglue_demo_stream_enum_unit"]
    assert plan.interfaces[0].operations[0].result.owned_name == "polyglue_token"
    assert any(item.name == "polyglue_demo_stream_int64_event" for item in AbiInventory(plan).types)


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Sensor { readings(): Stream<optional<DataRef>>; }", "cpp", "Stream elements with nested references, callbacks, views or streams are not implemented"),
        ("interface Peer { id(): int32; } record Holder { peer: Peer; } interface Sensor { readings(): Stream<Holder>; }", "cpp", "Stream elements with nested references, callbacks, views or streams are not implemented"),
        ("interface Sensor { readings(): Stream<int32>; }", "swift", "Streams currently require the C or C\\+\\+ target"),
    ],
)
def test_streams_reject_unsupported_elements_positions_and_targets(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_buffers_lower_to_views_and_shared_references(tmp_path):
    source = "record Frame { width: int32; pixels: DataRef; } interface Processor { checksum(data: DataView): uint32; invert(data: MutableDataView): void; frame(pixels: DataRef): Frame; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    checksum, invert, frame = plan.interfaces[0].operations

    assert [checksum.arguments[0].type.c_name, invert.arguments[0].type.c_name, frame.arguments[0].type.c_name] == ["polyglue_bytes_view", "polyglue_mutable_bytes_view", "polyglue_token"]
    assert plan.uses_buffers and plan.records[0].type.captures_buffers and "polyglue_demo_value_frame" in plan.checked_types()


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Processor { async keep(data: optional<DataRef>): void; }", "cpp", "Async operations pass DataRef only as a direct parameter or result"),
        ("record Frame { pixels: DataRef; } interface Processor { async load(): Frame; }", "cpp", "Async operations pass DataRef only as a direct parameter or result"),
        ("interface Processor { keep(data: DataRef): void; }", "kotlin", "Buffers currently cross synchronous C and C\\+\\+ operations"),
        ("record Frame { pixels: DataRef; }", "swift", "Buffers currently cross synchronous C and C\\+\\+ operations"),
    ],
)
def test_buffers_reject_unsupported_positions_and_targets(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_record_lists_order_layouts_and_reject_recursion_and_managed_targets(tmp_path):
    source = "record Point { x: int32; } record Shape { points: list<Point>; } interface Canvas { shapes(): list<Shape>; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [layout.c_name if hasattr(layout, "c_name") else layout.type.c_name for layout in plan.value_layouts] == ["polyglue_demo_value_point", "polyglue_demo_list_value_point", "polyglue_demo_value_shape", "polyglue_demo_list_value_shape"]
    assert [item.c_name for item in plan.record_lists] == ["polyglue_demo_list_value_point", "polyglue_demo_list_value_shape"] and not plan.optionals
    inventory = {item.name: item for item in AbiInventory(plan).types}
    assert inventory["polyglue_demo_list_value_point"].layouts[0].size == 16 and inventory["polyglue_owned_polyglue_demo_list_value_shape"].ownership == "owned"

    with pytest.raises(SemanticError, match="Recursive lists of records are not implemented"):
        Compiler.from_file(project(tmp_path / "recursive", "record Node { children: list<Node>; }")).validate("cpp")

    for name, declarations in (("field", "record Point { x: int32; } record Shape { points: list<Point>; }"), ("result", "enum Failure { Missing = 1 } record Point { x: int32; } interface Canvas { load(): Result<list<Point>, Failure>; }")):
        with pytest.raises(SemanticError, match="Lists of records currently require the C or C\\+\\+ target"):
            Compiler.from_file(project(tmp_path / name, declarations)).validate("kotlin")


def test_variants_lower_tagged_cases_with_owned_and_plain_layouts(tmp_path):
    source = "variant Reply { Text: string; Count: int32; Other: int32; Nothing; } variant Toggle { On; Off; } interface Service { reply(toggle: Toggle): Reply; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    reply = next(record for record in plan.records if record.type.c_name == "polyglue_demo_variant_reply")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [(case.logical_name, case.type.c_name) for case in reply.fields] == [("Text", "polyglue_bytes_view"), ("Count", "int32_t"), ("Other", "int32_t"), ("Nothing", "void")]
    assert reply.type.owned_name == "polyglue_owned_polyglue_demo_variant_reply" and {"polyglue_demo_variant_reply", "polyglue_demo_variant_toggle"} <= plan.checked_types()
    assert inventory["polyglue_owned_polyglue_demo_variant_reply"].tags == (0, 1, 2, 3) and [field.name for field in inventory["polyglue_owned_polyglue_demo_variant_reply"].layouts[0].fields] == ["initialized", "tag", "payload"]
    assert [field.name for field in inventory["polyglue_demo_variant_toggle"].layouts[0].fields] == ["tag"] and inventory["polyglue_demo_variant_toggle"].ownership == "value"
    assert next(node for node in plan.fingerprints if node.identity == ("demo", "Reply")).semantic != next(node for node in plan.fingerprints if node.identity == ("demo", "Toggle")).semantic


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("variant Reply { Text: string; }", "swift", "Variants currently require the C or C\\+\\+ target"),
        ("interface Service { id(): int32; } variant Reply { Service: Service; }", "cpp", "Variant payloads with interface references, callbacks or buffers are not implemented"),
        ("variant Reply { Data: DataRef; }", "cpp", "Variant payloads with interface references, callbacks or buffers are not implemented"),
        ("variant Reply { One; One; }", "cpp", "NATIVE_NAME_COLLISION|Duplicate"),
    ],
)
def test_variants_reject_unsupported_targets_and_payloads(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_temporal_types_lower_to_checked_epoch_values(tmp_path):
    source = "record Event { day: date; at: timestamp; length: duration; } interface Calendar { next(day: date): date; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [(field.type.c_name, field.type.temporal) for field in plan.records[0].fields] == [("polyglue_date", "date"), ("polyglue_timestamp", "timestamp"), ("polyglue_duration", "duration")]
    assert "polyglue_demo_value_event" in plan.checked_types()

    for name, declarations in (("field", "record Event { day: date; }"), ("operation", "interface Calendar { shift(by: duration): optional<timestamp>; }")):
        with pytest.raises(SemanticError, match="Dates, timestamps and durations currently require the C or C\\+\\+ target"):
            Compiler.from_file(project(tmp_path / name, declarations)).validate("dart")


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
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert "#define POLYGLUE_DEMO_LOW INT64_MIN\n" in header
    assert "#define POLYGLUE_DEMO_HIGH UINT64_C(18446744073709551615)\n" in header and "#define POLYGLUE_DEMO_COUNT INT16_C(-3)\n" in header and "#define POLYGLUE_DEMO_ENABLED UINT8_C(0)\n" in header
    assert "#define POLYGLUE_DEMO_RATIO 0x1.0000000000000p-1f\n" in header and "#define POLYGLUE_DEMO_ZERO (-0x0.0p+0)\n" in header
    assert 'static const polyglue_bytes_view POLYGLUE_DEMO_NAME = { (const uint8_t *)"a\\042\\077\\303\\251", UINT64_C(5) };' in header
    assert "#define POLYGLUE_DEMO_INITIAL POLYGLUE_DEMO_ENUM_MODE_READY\n" in header and "#define POLYGLUE_DEMO_GRANTED ((polyglue_demo_flags_access)UINT32_C(2))\n" in header
    assert "static const polyglue_demo_array_int32 POLYGLUE_DEMO_PRIMES = { polyglue_private_constant_polyglue_demo_primes, UINT64_C(2) };" in header
    assert "static const polyglue_demo_list_enum_mode POLYGLUE_DEMO_NOTHING = { NULL, UINT64_C(0) };" in header
    assert "inline constexpr int64_t LOW = INT64_MIN;" in cpp and "inline constexpr bool ENABLED = false;" in cpp and "inline constexpr Mode INITIAL = static_cast<Mode>(7);" in cpp
    assert "inline constexpr Access GRANTED = Access::fromBits(UINT32_C(2));" in cpp and 'inline constexpr ::std::string_view NAME{ "a\\042\\077\\303\\251", 5 };' in cpp
    assert 'inline const ::std::vector<::std::string> LABELS{ ::std::string("x", 1) };' in cpp and "inline const ::std::vector<Mode> NOTHING{};" in cpp and "#include <string_view>" in cpp


def test_public_constants_join_the_contract_and_reject_unsupported_forms(tmp_path):
    base = "const Limit: int32 = 1; interface Service { run(): void; }"
    previous = Compiler.from_file(project(tmp_path / "previous", base)).validate("cpp")
    updated = Compiler.from_file(project(tmp_path / "updated", base.replace("= 1", "= 2"))).validate("cpp")
    fingerprint = {node.identity: node for node in previous.fingerprints}[("demo", "Limit")]

    assert [(constant.c_name, constant.cpp_name) for constant in previous.constants] == [("POLYGLUE_DEMO_LIMIT", "LIMIT")]
    assert fingerprint.semantic != {node.identity: node for node in updated.fingerprints}[("demo", "Limit")].semantic

    cases = (
        ("swift", base, "Public constants currently require the C or C\\+\\+ target"),
        ("cpp", "const Maybe: optional<int32> = null; interface Service { run(): void; }", "Public constants of this type are not implemented"),
        ("cpp", "record Entry { id: int32; } const Entries: list<Entry> = []; interface Service { run(): void; }", "Public constants of this type are not implemented"),
        ("c", "enum Mode { Ready = 1 } const EnumModeReady: int32 = 1; interface Service { run(): void; }", "Native identifier collision: POLYGLUE_DEMO_ENUM_MODE_READY"),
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
    assert [field.name for field in inventory["polyglue_demo_interface_dog_table"].layouts[0].fields] == ["header", "base", "bark"]
    assert nodes[("demo", "Dog")].abi != nodes[("demo", "Other")].abi and interfaces["Other"].ancestors == ()

    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "{ polyglue_demo_interface_named_contract(), table ? &table->base.base.header : NULL }," in header and "destroy, 0u, NULL," in header
    assert "class Dog : public Animal {" in cpp and "static ::std::shared_ptr<Dog> cast(const ::std::shared_ptr<Named>& value);" in cpp
    assert "if (call.table == &Bridge<polyglue_demo_interface_dog_table>::table().base.base.header) {" in cpp


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Parent { id(): int32; } interface Child : Parent { run(): void; }", "swift", "Interface inheritance currently requires the C or C\\+\\+ target"),
        ("interface Parent { id(): int32; } interface Child : Parent { async run(): void; }", "cpp", "Inheritance of interfaces with async operations is not implemented"),
        ("interface Parent { id(): int32; } interface Child : Parent { Id(): int32; }", "cpp", "An operation that overloads an inherited operation is not implemented"),
    ],
)
def test_interface_inheritance_rejects_unsupported_hierarchies(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_interface_inheritance_rejects_a_base_from_another_module(tmp_path):
    config = layered_project(tmp_path / "layered", "import domain.Clock; interface Watch : Clock { tick(): void; }")
    analysis, manifests, _ = load_source_config(config)
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}

    with pytest.raises(SemanticError, match="Inheriting an interface of another module is not implemented"):
        lower_native(analysis, SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), "cpp", ("repository",), c_prefixes)


def test_generic_records_lower_concrete_instances_and_aliases(tmp_path):
    source = """
    record User { id: int32; }
    record Page<T> { items: list<T>; total: int32 = 0; }
    record Pair<A, B> { first: A; second: B; }
    specialize Page<User> as UserPage;
    private specialize Pair<int32, User> as Hidden;
    record Holder { page: UserPage; nested: Page<Page<int32>>; pairs: list<Pair<User, int32>>; maybe: optional<Pair<int32, User>>; deep: Page<UserPage>; }
    interface Service { load(): Page<string>; }
    """
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    records = {record.type.c_name: record for record in plan.records}
    holder = records["polyglue_demo_value_holder"]

    assert {"polyglue_demo_value_page_user", "polyglue_demo_value_page_page_int32", "polyglue_demo_value_page_int32", "polyglue_demo_value_pair_user_int32", "polyglue_demo_value_pair_int32_user", "polyglue_demo_value_page_string"} <= records.keys()
    assert [field.type.c_name for field in holder.fields[:2]] == ["polyglue_demo_value_page_user", "polyglue_demo_value_page_page_int32"] and holder.fields[2].type.record_element.cpp_name == "Pair<User, int32_t>"
    assert holder.fields[4].type.cpp_name == "Page<Page<User>>" and records["polyglue_demo_value_page_page_int32"].type.cpp_name == "Page<Page<int32_t>>" and records["polyglue_demo_value_page_user"].fields[1].default.payload == 0
    assert plan.templates == (("Page", ("T",)), ("Pair", ("A", "B"))) and [(alias.c_name, alias.cpp_name, alias.type.cpp_name) for alias in plan.aliases] == [("polyglue_demo_value_user_page", "UserPage", "Page<User>")]
    assert ("demo", "demo.Page<demo.User>") in {node.identity for node in plan.fingerprints} and ("demo", "UserPage") not in {node.identity for node in plan.fingerprints}

    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")
    assert "typedef polyglue_demo_value_page_user polyglue_demo_value_user_page;" in header and "polyglue_demo_value_hidden" not in header
    assert "template <typename A, typename B>\nstruct Pair;" in cpp and "template <>\nstruct Page<User> {" in cpp and "using UserPage = Page<User>;" in cpp and "    explicit Page(" in cpp


def generic_modules(root: Path, base: str, consumer: str) -> Path:
    root.mkdir()
    project(root / "base", base, "base")
    project(root / "consumer", consumer, "consumer")
    (root / "consumer" / "module.yaml").write_text("module: {name: consumer}\nsources: [main.idl]\ndependencies: {base: {path: ../base/module.yaml}}\n", encoding="utf-8")
    return root


@pytest.mark.parametrize(
    ("base", "consumer", "module", "message"),
    [
        ("record Box<T> { item: T; } record Holder { box: Box<int32>; }", "import base.Box; record Use { box: Box<int32>; }", ("consumer",), "Instances owned by another module are not implemented: base.Box<int32>"),
        ("record Box<T> { item: T; } record Holder { box: Box<int32>; }", "import base.Box; specialize Box<int32> as IntBox;", ("base",), "Instances owned by another module are not implemented"),
        ("record Box<T> { item: T; }", "import base.Box; specialize Box<int32> as IntBox;", ("consumer",), "Instances of a generic record defined in another module are not implemented"),
    ],
)
def test_generic_records_reject_instances_across_modules(tmp_path, base, consumer, module, message):
    root = generic_modules(tmp_path / "modules", base, consumer)
    analysis, manifests, _ = load_source_config(root / "consumer" / "module.yaml")
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}

    with pytest.raises(SemanticError, match=message):
        lower_native(analysis, SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), "cpp", module, c_prefixes)


def test_generic_records_require_the_c_or_cpp_target(tmp_path):
    with pytest.raises(SemanticError, match="Generic records currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path, "record Box<T> { item: T; } record Holder { box: Box<int32>; }")).validate("kotlin")


def test_explicit_names_apply_to_their_own_target_only(tmp_path):
    record_source = '@c.name("account") @cpp.name("Account") record UserRecord { @c.name("user_id") @cpp.name("userId") id: uint64; } interface Store { find(id: uint64): UserRecord; }'
    source = record_source + ' variant Reply { @c.name("plain") Text: string; @cpp.name("Count") @c.name("total") Number: int32; } callback Done(): void; interface Worker { run(@c.name("handler") @ownership("retained") done: Done): void; }'
    cpp = Compiler.from_file(project(tmp_path / "cpp", source)).validate("cpp")
    c = Compiler.from_file(project(tmp_path / "c", source)).validate("c")
    swift = Compiler.from_file(project(tmp_path / "swift", record_source)).validate("swift")
    record = next(item for item in cpp.records if not item.type.variant)
    reply = next(item for item in cpp.records if item.type.variant)
    worker = next(item for item in cpp.interfaces if item.cpp_name == "Worker")

    assert (record.type.c_name, record.type.cpp_name, record.fields[0].c_name, record.fields[0].cpp_name) == ("polyglue_demo_value_account", "Account", "user_id", "userId")
    assert [(case.c_name, case.cpp_name) for case in reply.fields] == [("plain", "Text"), ("total", "Count")]
    assert (worker.operations[0].arguments[0].c_name, worker.operations[0].arguments[0].type.lifetime) == ("handler", "retained")
    assert [(item.type.c_name, item.type.cpp_name) for item in c.records if not item.type.variant] == [("polyglue_demo_value_account", "UserRecord")]
    assert [(item.type.c_name, item.type.cpp_name) for item in swift.records] == [("polyglue_demo_value_account", "UserRecord")]


@pytest.mark.parametrize(
    ("source", "target", "code", "message"),
    [
        ('record User { @swift.name("label") name: string; }', "swift", "NATIVE_UNSUPPORTED", "@swift.name is not implemented here for the swift target"),
        ('@deprecated("old") record User { id: int32; }', "cpp", "NATIVE_UNSUPPORTED", "@deprecated is not implemented here for the cpp target"),
        ('record User { @c.name("b") a: int32; b: int32; }', "c", "NATIVE_NAME_COLLISION", "Native identifier collision: b"),
        ('record User { @cpp.name("count") a: int32; count: int32; }', "cpp", "NATIVE_NAME_COLLISION", "Native identifier collision: count"),
        ('record User { @cpp.name("2x") a: int32; }', "cpp", "NATIVE_NAME", "@cpp.name must be a valid C and C\\+\\+ identifier: 2x"),
        ('record User { @c.name("delete") a: int32; }', "c", "NATIVE_NAME", "@c.name must be a valid C and C\\+\\+ identifier: delete"),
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

    assert [operation.c_name for operation in service.operations] == ["findUint64", "findUserOptionalEnumMode", "findInterfaceSessionDataview", "findVoid", "lookup", "other"]
    assert {operation.cpp_name for operation in service.operations} == {"find", "other"} and service.operations[0].function == "polyglue_demo_call_service_find_uint64"


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Service { find(id: int32): int32; find(name: string): int32; }", "kotlin", "Overloaded operations currently require the C or C\\+\\+ target"),
        ("interface Service { find(data: bytes): int32; find(data: list<uint8>): int32; }", "cpp", "Native identifier collision: find"),
        ("callback First(): void; callback Second(): void; interface Service { run(done: First): void; run(done: Second): void; }", "cpp", "Native identifier collision: run"),
        ("interface Service { find(id: int32): int32; find_int32(): int32; find(name: string): int32; }", "c", "Native identifier collision: find_int32"),
        ("interface Parent { find(id: int32): int32; } interface Child : Parent { find(name: string): int32; }", "cpp", "An operation that overloads an inherited operation is not implemented"),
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
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert plan.uses_cancellation and [argument.type.cpp_name for argument in plan.interfaces[0].operations[1].arguments] == ["int32_t", "::polyglue::CancellationToken"]
    assert "#include <polyglue/cancellation.h>" in header and "    if (requested1) {\n        return POLYGLUE_CANCELLED;" in header
    assert "polyglue_cancel_token_retain(arg2, &retained2)" in header and "polyglue_demo_async_downloader_download_arguments_destroy(arguments);" in header
    assert "polyglue_async_start_observing(prepared, cancellation ? *cancellation : arg2, operation)" in header
    assert "#include <polyglue/cancellation.hpp>" in cpp and "::polyglue::detail::CancellationAbi::retain(arg1)" in cpp


@pytest.mark.parametrize(
    ("source", "target"),
    [
        ("record Job { cancellation: CancellationToken; }", "cpp"),
        ("interface Service { token(): CancellationToken; }", "cpp"),
        ("interface Service { run(token: optional<CancellationToken>): void; }", "cpp"),
        ("interface Service { run(first: CancellationToken, second: CancellationToken): void; }", "cpp"),
        ("interface Service { run(token: CancellationToken): void; }", "swift"),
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

    assert (find.result.c_name, find.result.captures_providers) == ("polyglue_demo_optional_interface_greeter", True)
    assert (load.result.c_name, load.result.captures_providers) == ("polyglue_demo_result_17_interface_greeter_enum_failure", True)
    assert (all_greeters.result.c_name, all_greeters.result.record_element.interface, all_greeters.result.captures_providers) == ("polyglue_demo_list_interface_greeter", "polyglue_demo_interface_greeter", True)
    assert plan.records[0].type.captures_providers


def test_data_refs_cross_optionals_results_lists_and_async_operations(tmp_path):
    source = "enum Failure { Missing = 1 } record Page { cover: optional<DataRef>; chunks: list<DataRef>; } interface Archive { find(): optional<DataRef>; load(): Result<DataRef, Failure>; echo(page: optional<Page>): list<DataRef>; } interface Loader { async fetch(): DataRef; async measure(data: DataRef, cancellation: CancellationToken): uint64; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    archive = next(interface for interface in plan.interfaces if interface.cpp_name == "Archive")

    assert [operation.result.c_name for operation in archive.operations] == ["polyglue_demo_optional_data_ref", "polyglue_demo_result_8_data_ref_enum_failure", "polyglue_demo_list_data_ref"]
    assert all(operation.result.captures_buffers for operation in archive.operations) and plan.uses_buffers
    assert "polyglue_data_retain(arg1, &retained1)" in header and "polyglue_data_clear(&arguments->arg1);" in header
    assert "polyglue_demo_async_loader_fetch_result_destroy" in header and "(void)cursor;" in header


def test_nested_collections_and_optional_elements_order_their_element_layouts(tmp_path):
    source = "record Board { scores: list<optional<int32>>; rounds: list<list<int32>>; teams: list<list<Player>>; best: optional<Player>; } record Player { name: string; } interface League { grid(): list<list<int32>>; }"
    plan = Compiler.from_file(project(tmp_path / "cpp", source)).validate("cpp")
    names = [layout.type.c_name if hasattr(layout, "fields") else layout.c_name for layout in plan.value_layouts]
    board = next(record for record in plan.records if record.type.c_name == "polyglue_demo_value_board")

    assert [field.type.c_name for field in board.fields] == ["polyglue_demo_list_optional_int32", "polyglue_demo_list_list_int32", "polyglue_demo_list_list_value_player", "polyglue_demo_optional_value_player"]
    assert names.index("polyglue_demo_optional_int32") < names.index("polyglue_demo_list_optional_int32") and names.index("polyglue_demo_value_player") < names.index("polyglue_demo_list_value_player") < names.index("polyglue_demo_list_list_value_player") < names.index("polyglue_demo_value_board")
    assert board.fields[2].type.record_element.record_element.owned_name == "polyglue_owned_polyglue_demo_value_player" and board.fields[3].type.optional_payload.owned_name == "polyglue_owned_polyglue_demo_value_player"

    with pytest.raises(SemanticError, match="Lists of records currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path / "kotlin", "interface League { grid(): list<list<int32>>; }")).validate("kotlin")


def test_sets_and_maps_lower_distinct_key_arrays(tmp_path):
    source = "enum Mode { On = 1 } record Item { tags: set<string>; } record Stock { counts: map<string, int32>; items: map<uint64, Item>; modes: set<Mode>; } interface Inventory { group(names: set<bool>): map<Mode, list<string>>; }"
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    stock = next(record for record in plan.records if record.type.c_name == "polyglue_demo_value_stock")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [field.type.c_name for field in stock.fields] == ["polyglue_demo_map_6_string_int32", "polyglue_demo_map_6_uint64_value_item", "polyglue_demo_set_enum_mode"]
    assert stock.fields[1].type.map_value.owned_name == "polyglue_owned_polyglue_demo_value_item" and not stock.fields[2].type.record
    assert [field.name for field in inventory["polyglue_demo_map_6_string_int32_owned_entry"].layouts[0].fields] == ["key", "value"] and inventory["polyglue_demo_set_bool"].kind == "set"
    assert {layout.c_name for layout in plan.keyed} == {"polyglue_demo_set_string", "polyglue_demo_map_6_string_int32", "polyglue_demo_map_6_uint64_value_item", "polyglue_demo_set_enum_mode", "polyglue_demo_set_bool", "polyglue_demo_map_9_enum_mode_list_string"}


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Inventory { run(values: set<uuid>): void; }", "cpp", "Native type is not implemented: uuid"),
        ("callback Done(): void; interface Inventory { run(values: map<int32, Done>): void; }", "cpp", "Map values with callbacks, cancellation tokens or streams are not implemented"),
        ("interface Inventory { run(values: set<int32>): void; }", "swift", "Sets and maps currently require the C or C\\+\\+ target"),
        ("record Stock { counts: map<string, int32>; }", "kotlin", "Sets and maps currently require the C or C\\+\\+ target"),
    ],
)
def test_sets_and_maps_reject_unsupported_keys_values_and_targets(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_streams_carry_owned_elements_as_snapshots(tmp_path):
    source = "record Post { title: string; tags: list<string>; } interface Feed { titles(): Stream<string>; posts(): Stream<Post>; batches(): Stream<list<int32>>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    inventory = {item.name: item for item in AbiInventory(plan).types}

    assert [stream.stream for stream in plan.streams] == ["polyglue_demo_stream_string", "polyglue_demo_stream_value_post", "polyglue_demo_stream_list_int32"]
    assert [field.name for field in inventory["polyglue_demo_stream_value_post_event"].layouts[0].fields] == ["kind", "status", "value", "item"] and inventory["polyglue_demo_stream_value_post_event"].ownership == "owned"
    assert "polyglue_demo_list_int32" in {item.c_name for item in plan.arrays}


def test_async_operations_retain_direct_interface_references(tmp_path):
    source = "interface Agent { name(): int32; } interface Broker { async hire(): Agent; async introduce(agent: Agent): int32; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    compiler.generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert "polyglue_provider_retain(arg1, &retained1)" in header and "polyglue_provider_clear(&arguments->arg1);" in header
    assert "polyglue_demo_async_broker_hire_result_destroy" in header and "status = polyglue_provider_retain(result, &retained);" in header
    assert "const ::polyglue::detail::ContextReference scope(ticket);" in cpp and "::polyglue::detail::ProviderScope providers(storedContext.token());" in cpp

    for source in ("interface Agent { name(): int32; } interface Broker { async hire(): optional<Agent>; }", "callback Done(): void; interface Broker { async run(done: Done): void; }"):
        with pytest.raises(SemanticError, match="Async operations pass interface references only as a direct parameter or result, without callbacks"):
            Compiler.from_file(project(tmp_path / f"rejected-{len(source)}", source)).validate("cpp")


def test_async_streams_move_sources_and_retain_reference_items(tmp_path):
    source = "interface Broker { name(): int32; } interface Ticker { async quotes(): Stream<int32>; snapshots(): Stream<DataRef>; brokers(): Stream<Broker>; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert plan.uses_buffers and "polyglue_demo_async_ticker_quotes_result_destroy" in header and "*(polyglue_token *)(uintptr_t)delivery.data = moved;" in header
    assert "polyglue_data_retain(value, &*data)" in header and "polyglue_provider_retain(value, &*data)" in header
    assert "const ::polyglue::detail::ContextReference scope(producer);" in cpp


def test_service_keys_use_the_logical_interface_identity(tmp_path):
    source = '@cpp.name("Sensor") @c.name("probe") interface Device { name(): int32; } interface Loader { async load(): int32; }'
    output = tmp_path / "out"
    Compiler.from_file(project(tmp_path / "input", source)).generate("cpp", output)
    header = (output / "polyglue-native.h").read_text(encoding="utf-8")
    cpp = (output / "polyglue-native.hpp").read_text(encoding="utf-8")

    assert 'identity[] = "demo.Device";' in header and 'identity[] = "demo.Loader";' in header
    assert "struct ServiceTraits<::demo::Sensor>" in cpp and "using Implementation = ::demo::Loader::Provider;" in cpp
    assert "return polyglue_demo_interface_loader_service_key();" in cpp
