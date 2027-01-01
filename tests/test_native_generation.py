import json
import re
from hashlib import sha256
from pathlib import Path

import pytest
from filelock import FileLock
from native_headers import read_api
from swift_output import swift_text

from polyglue import project_manifest
from polyglue.cli import main
from polyglue.compiler import Compiler
from polyglue.instance_naming import InstanceNaming
from polyglue.native_lowering import lower_native
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config
from polyglue.source_span import SourceSpan
from polyglue.template_loader import TemplateLoader

SOURCE = """
record Outer { item: Inner; }
record Inner { account_id: uint64; }
interface Store { load(input: Outer, count: int16): Outer; reset(): void; }
"""


# The files of the shared source. Every target writes the C++ API and its bridge, and the target C also writes the C API and the C++ files that implement it.
CPP_FILES = ("cpp/demo/Inner.hpp", "cpp/demo/Outer.hpp", "cpp/demo/Store.hpp", "bridge/common/demo/module-types.hpp", "bridge/common/demo/Store.hpp", "bridge/common/demo/Store.cpp")
C_FILES = ("c/demo/inner.h", "c/demo/outer.h", "c/demo/store.h", "c/internal/demo/module-types.hpp", "c/internal/demo/store.cpp", *CPP_FILES)


def project(root: Path, source: str = SOURCE, name: str = "demo") -> Path:
    root.mkdir(exist_ok=True)
    config = root / "module.yaml"
    config.write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return config


def generated(root: Path, source: str, target: str = "cpp") -> Path:
    Compiler.from_file(project(root / "module", source)).generate(target, root / "out")
    return root / "out"


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def test_c_and_cpp_write_their_files_reproducibly_and_record_them(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input"))
    c = tmp_path / "input/c"
    cpp = tmp_path / "input/cpp"

    assert compiler.generate("c", c) == C_FILES
    assert compiler.generate("cpp", cpp) == CPP_FILES
    assert all((c / name).read_bytes() == (cpp / name).read_bytes() for name in CPP_FILES)

    bundles = json.loads(text(cpp / "polyglue-manifest.json"))["bundles"]
    assert bundles.keys() == {"demo"} and bundles["demo"].keys() == {"cpp"}
    assert bundles["demo"]["cpp"]["files"] == {name: sha256((cpp / name).read_bytes()).hexdigest() for name in CPP_FILES}

    counterpart = Compiler.from_file(project(tmp_path / "relocated"))
    other = tmp_path / "relocated/cpp"
    counterpart.generate("cpp", other)

    def snapshot(bundle: Path):
        return {path.relative_to(bundle): path.read_bytes() for path in bundle.rglob("*") if path.is_file()}

    assert snapshot(cpp) == snapshot(other)


def test_the_public_c_and_cpp_api_of_a_record_and_an_interface(tmp_path):
    output = generated(tmp_path, SOURCE, "c")
    outer = text(output / "c/demo/outer.h")
    store = text(output / "c/demo/store.h")

    assert "#include <demo/inner.h>\n" in outer and "typedef struct demo_outer {\n    demo_inner item;\n} demo_outer;" in outer
    assert "uint64_t accountId;" in text(output / "c/demo/inner.h")
    assert "polyglue_status demo_store_load(demo_store_ref self, demo_outer input, int16_t count, demo_outer *result, polyglue_error_details **details);" in store
    assert "polyglue_status demo_store_reset(demo_store_ref self, polyglue_error_details **details);" in store

    # A function the app writes answers through a reply, and one that returns nothing has none.
    assert "polyglue_status (*load)(void *cookie, demo_outer input, int16_t count, polyglue_reply *reply, polyglue_error_details **details);" in store
    assert "polyglue_status (*reset)(void *cookie, polyglue_error_details **details);" in store

    cpp = text(output / "cpp/demo/Store.hpp")
    assert "class Store {" in cpp and "virtual ~Store() = default;" in cpp
    assert "virtual Outer load(Outer input, std::int16_t count) = 0;" in cpp and "virtual void reset() = 0;" in cpp
    assert "std::uint64_t accountId{};" in text(output / "cpp/demo/Inner.hpp") and "Inner item;" in text(output / "cpp/demo/Outer.hpp")


# The C++ code finds a namespace of the app also where the support or the module has one with the same name.
@pytest.mark.parametrize(("module", "namespace", "qualified"), [("demo", "app::demo", "app::demo::"), ("bridge", "bridge", "::bridge::"), ("demo", "app::demo::app", "::app::demo::app::")])
def test_a_cpp_namespace_reaches_every_qualified_name(tmp_path, module, namespace, qualified):
    config = project(tmp_path / "module", SOURCE, module)
    config.write_text(text(config) + f'targets: {{cpp: {{namespace: "{namespace}"}}}}\n', encoding="utf-8")
    Compiler.from_file(config).generate("c", tmp_path / "out")

    assert f"namespace {namespace} {{" in text(tmp_path / f"out/cpp/{module}/Outer.hpp")
    assert f"Record<{qualified}Outer> : Members<&{qualified}Outer::item>" in text(tmp_path / f"out/bridge/common/{module}/module-types.hpp")
    assert f"&{qualified}Store::load" in text(tmp_path / f"out/bridge/common/{module}/Store.hpp")
    assert f"{module}_store_load(" in text(tmp_path / f"out/c/{module}/store.h")


def test_async_operations_and_streams_in_c_and_cpp(tmp_path):
    source = "record Value { count: int32; } interface Store +c +cpp { static async open(name: string): Store; async load(input: Value): Value; async reset(): void; watch(): Stream<Value>; async quotes(): Stream<int32>; }"
    output = generated(tmp_path, source)
    header = text(output / "c/demo/store.h")
    cpp = text(output / "cpp/demo/Store.hpp")

    assert "#include <polyglue/async.h>" in header and "#include <polyglue/stream.h>" in header
    assert "/* result: demo_value */\npolyglue_status demo_store_load(demo_store_ref self, demo_value input, polyglue_token *operation, polyglue_error_details **details);" in header
    assert "polyglue_status (*load)(void *cookie, demo_value input, polyglue_completion completion, polyglue_error_details **details);" in header
    assert "\npolyglue_status demo_store_reset(demo_store_ref self, polyglue_token *operation, polyglue_error_details **details);" in header
    assert "/* result: stream of demo_value */\npolyglue_status demo_store_watch(demo_store_ref self, polyglue_token *result, polyglue_error_details **details);" in header

    # The marker +c gives the static operation a function that the app writes.
    assert "polyglue_status demo_store_open_implementation(polyglue_bytes_view name, polyglue_completion completion, polyglue_error_details **details);" in header

    assert "    polyglue::Future<Value> load(Value input);\n    virtual void load(Value input, polyglue::Completion<Value> completion) = 0;" in cpp
    assert "    static polyglue::Future<std::shared_ptr<Store>> open(std::string name);\n    static void open(std::string name, polyglue::Completion<std::shared_ptr<Store>> completion);" in cpp
    assert "polyglue::Future<void> reset();" in cpp and "virtual polyglue::StreamSource<Value> watch() = 0;" in cpp and "polyglue::Future<polyglue::StreamSource<std::int32_t>> quotes();" in cpp


# An interface that names its implementations can be implemented in C only with the marker +c, and Swift uses the C API too.
@pytest.mark.parametrize(("markers", "table"), [("", True), ("+c", True), ("+swift", True), ("+cpp", False)])
def test_only_an_interface_that_c_code_implements_has_a_table(tmp_path, markers, table):
    header = text(generated(tmp_path, f"interface Store {markers} {{ load(): int32; }}", "c") / "c/demo/store.h")

    assert ("typedef struct demo_store_table {" in header, "demo_store_implement(" in header) == (table, table)
    assert "polyglue_status demo_store_load(" in header


def test_enums_and_flags_in_c_and_cpp_are_part_of_the_contract(tmp_path):
    shapes = "flags Rights { None = 0, Read = 1, High = 2147483648, All = 2147483649 } record Input { state: State; rights: Rights; } interface Store { async save(input: Input): Rights; load(): State; }"
    source = f"enum State {{ Default = -2147483648, Open = 32 }} {shapes}"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("c")
    reordered = Compiler.from_file(project(tmp_path / "reordered", source.replace("Default = -2147483648, Open = 32", "Open = 32, Default = -2147483648"))).validate("cpp")
    changed = Compiler.from_file(project(tmp_path / "changed", source.replace("Open = 32", "Open = 33"))).validate("cpp")

    assert [enum.known_mask for enum in plan.enums] == [2147483649, 0]
    assert plan.interfaces[0].contract == reordered.interfaces[0].contract
    assert plan.interfaces[0].contract != changed.interfaces[0].contract

    compiler.generate("c", tmp_path / "out")
    state = text(tmp_path / "out/c/demo/state.h")
    rights = text(tmp_path / "out/c/demo/rights.h")
    assert "typedef int32_t demo_state;" in state and "#define DEMO_STATE_DEFAULT ((demo_state)INT32_MIN)" in state
    assert "typedef uint32_t demo_rights;" in rights and "#define DEMO_RIGHTS_HIGH ((demo_rights)2147483648u)" in rights
    assert "enum class State : std::int32_t {\n    Default = INT32_MIN,\n    Open = 32,\n};" in text(tmp_path / "out/cpp/demo/State.hpp")

    flags = text(tmp_path / "out/cpp/demo/Rights.hpp")
    assert "class Rights : public polyglue::Flags<Rights, 2147483649u> {" in flags and "inline constexpr Rights Rights::High = Rights::fromBits(2147483648);" in flags
    # The support checks a closed enum by its values, and flags carry their mask themselves.
    assert "Values<demo::State::Default, demo::State::Open>" in text(tmp_path / "out/bridge/common/demo/module-types.hpp") and "Rights" not in text(tmp_path / "out/bridge/common/demo/module-types.hpp")


def test_operations_can_be_named_like_common_cpp_functions(tmp_path):
    source = "interface Builder { bind(): int32; connect(): int32; cast(): int32; header(): int32; base(): int32; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert [operation.cpp_name for operation in plan.interfaces[0].operations] == ["bind", "connect", "cast", "header", "base"]


def test_cli_validates_without_writing_and_generates_native_files(tmp_path, capsys):
    config = project(tmp_path)
    config.write_text(config.read_text(encoding="utf-8") + "targets: {c: {}}\n", encoding="utf-8")
    assert main(["support", "--config", str(config)]) == 0
    capsys.readouterr()
    destination = tmp_path / "bindings"
    initial = set(tmp_path.rglob("*"))
    arguments = ["--config", str(config), "--target", "c", "--json"]

    assert main(["validate", *arguments]) == 0
    assert json.loads(capsys.readouterr().out) == {"modules": [{"module": "demo", "targets": ["c"]}]}
    assert set(tmp_path.rglob("*")) == initial
    assert main(["generate", *arguments, "--output", str(destination)]) == 0
    assert json.loads(capsys.readouterr().out) == {"outputs": [{"module": "demo", "target": "c", "output": str(destination), "files": list(C_FILES)}]}


def test_cli_generates_every_declared_target_into_its_configured_output(tmp_path, capsys):
    config = project(tmp_path)
    no_targets = ["--config", str(config)]

    assert main(["validate", *no_targets]) == 1
    assert "TARGET_REQUIRED: Choose --target or declare targets" in capsys.readouterr().err

    config.write_text("module: {name: demo}\nsources: [main.idl]\ntargets:\n  c: {prefix: app_demo, output: build/native/c}\n  cpp: {}\n", encoding="utf-8")
    assert main(["support", *no_targets]) == 0
    capsys.readouterr()

    assert main(["validate", *no_targets]) == 0
    assert capsys.readouterr().out == "Validated c, cpp bindings for demo.\n"
    assert main(["generate", *no_targets, "--output", str(tmp_path / "out")]) == 1
    assert "Choose --target when --output is used" in capsys.readouterr().err
    assert main(["generate", *no_targets]) == 0
    assert capsys.readouterr().out == f"Generated {len(C_FILES)} c files for demo in {tmp_path / 'build/native/c'}.\nGenerated {len(CPP_FILES)} cpp files for demo in {tmp_path / 'generated'}.\n"
    assert "struct app_demo_outer" in text(tmp_path / "build/native/c/c/demo/outer.h")
    assert (tmp_path / "generated/cpp/demo/Outer.hpp").is_file()

    (tmp_path / "elsewhere").mkdir()
    (tmp_path / "build/native").rename(tmp_path / "moved")
    (tmp_path / "build/native").symlink_to(tmp_path / "elsewhere")
    assert main(["generate", *no_targets, "--target", "c"]) == 1
    assert "OUTPUT_PATH: Use an output folder without symlink components" in capsys.readouterr().err
    assert not any((tmp_path / "elsewhere").iterdir())


@pytest.mark.parametrize(
    ("declarations", "code"),
    [
        ("", "NATIVE_EMPTY"),
        ("record Empty {}", "NATIVE_UNSUPPORTED"),
        ("record Value { tags: set<string> = []; }", "NATIVE_UNSUPPORTED"),
        ('record Value { days: list<date> = ["2026-01-01"]; }', "NATIVE_UNSUPPORTED"),
        ("@other record Value { id: int32; }", "ANNOTATION_UNKNOWN"),
        ("callback Ping(pong: Pong): void; callback Pong(ping: Ping): void; interface Service { run(ping: Ping): void; }", "NATIVE_UNSUPPORTED"),
        ('callback Done(): void; interface Service { run(@ownership("borrowed") done: Done): void; }', "ANNOTATION_ARGUMENTS"),
        ("callback Done(): void; interface Service { run(@ownership(1) done: Done): void; }", "ANNOTATION_ARGUMENTS"),
        ("callback Done(): void; interface Service { run(@swift.main_actor done: Done): void; }", "ANNOTATION_PLACEMENT"),
        ('callback Done(): void; interface Service { run(@ownership("retained") @ownership("retained") done: Done): void; }', "ANNOTATION_DUPLICATE"),
        ('interface Service { run(@ownership("retained") count: int32): void; }', "NATIVE_UNSUPPORTED"),
        ("interface Service { static load(): int32; loadData(): int32; }", "STATIC_WITHOUT_NATIVE"),
        ("interface Service +ruby { loadData(): int32; }", "UNKNOWN_IMPLEMENTATION"),
        ("interface Service +cpp +kotlin +cpp { loadData(): int32; }", "DUPLICATE_IMPLEMENTATION"),
        ("record Value { new: int32; }", "NATIVE_NAME"),
        ("record Value { _2: int32; }", "NATIVE_NAME"),
        ("record FooBar { id: int32; } record Foo_Bar { id: int32; }", "NATIVE_NAME_COLLISION"),
        ("enum State { NotReady = 0, not_ready = 1 }", "NATIVE_NAME_COLLISION"),
        ("flags Rights { Rights = 1 }", "NATIVE_NAME_COLLISION"),
        ("record Value { item1: int32; item_1: int32; }", "NATIVE_NAME_COLLISION"),
        ('interface Service { @c.name("load") first(): int32; @c.name("load") second(): int32; }', "NATIVE_NAME_COLLISION"),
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


def test_scalar_record_defaults_are_applied_by_managed_constructors(tmp_path):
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

    for target in ("dart", "objc", "swift", "kotlin", "wasm"):
        compiler.generate(target, tmp_path / target)

    swift = swift_text(tmp_path / "swift")
    assert r'String? = "\u{0}💡\"$"' in swift
    assert "Float = -0.0" in swift
    assert "Double = 5e-324" in swift
    assert "Mode = Mode.ready" in swift

    kotlin = (tmp_path / "kotlin/kotlin/demo/Settings.kt").read_text(encoding="utf-8")
    assert r'String? = "\u0000\ud83d\udca1\"\$"' in kotlin
    assert "Long = Long.MIN_VALUE" in kotlin
    assert "Boolean = false," in kotlin
    assert "Float = -0.0f" in kotlin
    assert "Double = 5e-324" in kotlin
    assert "Rights? = Rights." in kotlin
    assert "val account: Int," in kotlin

    wasm = (tmp_path / "wasm/js/demo.mjs").read_text(encoding="utf-8")
    assert r'label = "\u0000\ud83d\udca1\"$"' in wasm
    assert "maximum = 18446744073709551615n" in wasm
    assert "negativeZero = -0.0" in wasm
    assert "tiny = 5e-324" in wasm
    assert "mode = Mode.Ready" in wasm
    assert "rights = Rights.High" in wasm

    dart = (tmp_path / "dart/dart/lib/src/settings.dart").read_text(encoding="utf-8")
    assert r'this.label = "\u0000\ud83d\udca1\"\$"' in dart
    assert "BigInt? maximum" in dart
    assert "BigInt.parse('18446744073709551615')" in dart
    assert "this.negativeZero = -0.0" in dart
    assert "this.mode = Mode.ready" in dart
    assert "this.rights = Rights.high" in dart
    assert "this.attachment," in dart or "this.attachment}" in dart

    objc = (tmp_path / "objc/objc/internal/demo-settings.mm").read_text(encoding="utf-8")
    assert all(f" {value}" in objc for value in ('initWithLabel:@"\\000💡\\"$"', "enabled:NO", "debugEnabled:@(YES)", "maximum:UINT64_C(18446744073709551615)", "negativeZero:(-0.0f)", "mode:DemoModeReady", "rights:@(2147483648u)", "attachment:nil"))


def test_scalar_arrays_reach_managed_types_with_their_defaults(tmp_path):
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
    compiler.generate("swift", tmp_path / "swift")
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("dart", tmp_path / "dart")
    swift = swift_text(tmp_path / "swift")
    kotlin = tmp_path / "kotlin/kotlin/demo"

    assert "samples: [Float] = [-0.0, 1.5], enabled: [Bool] = [true, false], exact: [UInt64]? = nil, maximum: [UInt64] = [18446744073709551615], empty: [Int32] = []" in swift
    assert "Bridge.List<Bridge.Number<Double>>.read(input)" in swift
    model = (kotlin / "Value.kt").read_text(encoding="utf-8")
    assert "@file:OptIn(ExperimentalUnsignedTypes::class)" in model
    assert "samples: FloatArray = floatArrayOf(-0.0f, 1.5f)," in model
    assert "BooleanArray = booleanArrayOf(true, false)" in model and "intArrayOf()" in model and "ULongArray? = null" in model
    api = (kotlin / "Store.kt").read_text(encoding="utf-8")
    assert "suspend fun convert(input: DoubleArray): UShortArray" in api

    dart = tmp_path / "dart/dart/lib/src"
    model = (dart / "value.dart").read_text(encoding="utf-8")
    assert "Float32List.fromList([-0.0, 1.5])" in model
    assert "List<bool>.of([true, false])" in model
    assert "List<BigInt>.of([BigInt.parse('18446744073709551615')])" in model
    interface = (dart / "store.dart").read_text(encoding="utf-8")
    assert "Result<List<BigInt>, Float64List?> read(Value value);" in interface
    assert "Future<Uint16List> convert(Float64List input);" in interface


def test_rejects_wrong_targets_empty_selection_and_ambiguous_module_choice(tmp_path):
    first = tmp_path / "first"
    config = project(first)
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("ruby")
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


def test_project_generates_every_module_like_separate_generation(tmp_path, capsys):
    repository = "record Account { id: uint64; } interface Accounts { count(): int32; }"
    together = layered_project(tmp_path / "together", repository)
    separate = layered_project(tmp_path / "separate", repository).parent

    for config in (together, separate / "domain/module.yaml", separate / "repository/module.yaml"):
        assert main(["support", "--config", str(config)]) == 0

    capsys.readouterr()
    assert main(["generate", "--config", str(together)]) == 0
    output = capsys.readouterr().out.splitlines()
    assert output[0] == f"Generated 11 c files for domain in {tmp_path / 'together/domain/generated'}."
    assert len(output) == 4
    assert main(["generate", "--config", str(together), "--target", "c", "--output", str(tmp_path / "out")]) == 1
    assert "MODULE_REQUIRED: Choose --module or use a module YAML when --output is used" in capsys.readouterr().err
    assert main(["generate", "--config", str(together), "--module", "repository", "--target", "c", "--output", str(tmp_path / "out")]) == 0
    assert capsys.readouterr().out == f"Generated 9 c files for repository in {tmp_path / 'out'}.\n"
    assert main(["validate", "--config", str(together), "--module", "domain"]) == 0
    assert "repository" not in capsys.readouterr().out

    for module in ("domain", "repository"):
        assert main(["generate", "--config", str(separate / module / "module.yaml")]) == 0

    bundles = json.loads((tmp_path / "together/polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]

    for module in ("domain", "repository"):
        left = tmp_path / "together" / module / "generated"
        right = separate / module / "generated"
        alone = json.loads((separate / module / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"][module]
        names = {path.relative_to(left).as_posix() for path in left.rglob("*") if path.is_file()}

        # A module generated alone keeps its support beside its code, and a project has one for all.
        assert names == {path.relative_to(right).as_posix() for path in right.rglob("*") if path.is_file() and not path.is_relative_to(right / "support")}
        assert names == {name for target in ("c", "cpp") for name in bundles[module][target]["files"]}
        assert all((left / name).read_bytes() == (right / name).read_bytes() for name in names)
        assert all(bundles[module][target][key] == alone[target][key] for target in ("c", "cpp") for key in ("abi", "files", "public_api"))


@pytest.mark.parametrize("module", ["std", "class"])
def test_reserved_cpp_namespace_requires_an_override_without_changing_the_idl(tmp_path, module):
    config = project(tmp_path, "record Item { id: int32; }", module)
    original = config.read_text(encoding="utf-8")

    # Every target writes the C++ API, so each one needs a namespace that C++ accepts.
    for target in ("c", "cpp"):
        with pytest.raises(SemanticError, match="Set targets.cpp.namespace") as raised:
            Compiler.from_file(config).validate(target)

        assert raised.value.code == "NATIVE_NAME"

    config.write_text(original + "targets: {cpp: {namespace: app::example}}\n", encoding="utf-8")
    assert Compiler.from_file(config).validate("c").module == (module,)


def test_a_deleted_generated_file_is_written_again(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    compiler.generate("cpp", root)
    header = root / "cpp/demo/Store.hpp"
    original = header.read_bytes()

    header.unlink()
    compiler.generate("cpp", root)
    assert header.read_bytes() == original


def test_overwriting_owned_files_never_replaces_a_file_of_the_app(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    header = tmp_path / "generated/c/demo/store.h"
    header.parent.mkdir(parents=True)
    header.write_text("mine", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        compiler.generate("c", tmp_path / "generated", overwrite_owned=True)

    assert raised.value.code == "OUTPUT_UNOWNED"
    assert header.read_text(encoding="utf-8") == "mine" and list(header.parent.iterdir()) == [header]


# Overwriting owned files needs a manifest that says which files are owned, so no setting replaces a file through an invalid one.
def test_an_invalid_inventory_in_the_manifest_authorizes_nothing(tmp_path, monkeypatch):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    compiler.generate("cpp", root)
    manifest = root / "polyglue-manifest.json"
    valid = manifest.read_text(encoding="utf-8")
    invalid = []

    for files in ([], {"NUL.kt": "0" * 64}, {"a": 123}, {"a": "invalid"}, {"A": "0" * 64, "a": "0" * 64}):
        document = json.loads(valid)
        document["bundles"]["demo"]["cpp"]["files"] = files
        invalid.append(json.dumps(document))

    def assert_unowned(contents: str):
        manifest.write_text(contents, encoding="utf-8")

        with pytest.raises(SemanticError) as raised:
            compiler.generate("cpp", root, overwrite_owned=True)

        assert raised.value.code == "OUTPUT_UNOWNED"
        assert manifest.read_text(encoding="utf-8") == contents

    for contents in ("null", *invalid):
        assert_unowned(contents)

    monkeypatch.setattr(project_manifest, "MAX_MANIFEST_BYTES", len(valid) - 1)
    assert_unowned(valid)


def test_an_explicit_output_rejects_symlinks_and_a_folder_without_a_name(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    root.mkdir()
    outside = tmp_path / "outside"
    outside.mkdir()
    redirect = tmp_path / "redirect"
    redirect.symlink_to(outside, target_is_directory=True)

    def assert_bad_path(path: Path):
        with pytest.raises(SemanticError) as raised:
            compiler.generate("c", path)

        assert raised.value.code == "OUTPUT_PATH"

    assert_bad_path(redirect / "bundle")
    assert_bad_path(Path(tmp_path.anchor))
    lock = root / ".polyglue.lock"
    lock.symlink_to(outside / "not-owned")
    assert_bad_path(root)
    assert not any(outside.iterdir()) and list(root.iterdir()) == [lock]


def test_concurrent_generation_does_not_mutate_while_locked(tmp_path):
    compiler = Compiler.from_file(project(tmp_path))
    root = tmp_path / "generated"
    root.mkdir()
    lock = root / ".polyglue.lock"

    with FileLock(lock, preserve_lock_file=True), pytest.raises(SemanticError) as raised:
        compiler.generate("c", root)

    assert raised.value.code == "OUTPUT_BUSY"
    assert list(root.iterdir()) == [lock]


# Every container of C has one fixed type, and the comment beside it says what it holds.
def test_containers_in_c_and_cpp(tmp_path):
    source = """
enum Mode { On = 1 }
record Session { id: string; }
record Values {
    names: list<string>;
    blob: list<uint8>;
    modes: set<Mode>;
    counts: map<string, list<optional<int32>>>;
    best: optional<Session>;
    outcome: Result<Session, Mode>;
    history: list<Result<void, Mode>>;
    ids: optional<list<uuid>>;
}
interface Login { start(values: Values, names: set<bool>): Result<Session, Mode>; end(): Result<void, string>; }
"""
    output = generated(tmp_path, source, "c")
    values = text(output / "c/demo/values.h")
    login = text(output / "c/demo/login.h")
    cpp = text(output / "cpp/demo/Values.hpp")

    assert "polyglue_list names; /* list of polyglue_bytes_view */" in values and "    polyglue_bytes_view blob;\n" in values
    assert "polyglue_list modes; /* set of demo_mode */" in values and "polyglue_map counts; /* map of polyglue_bytes_view to list of optional int32_t */" in values
    assert "    const demo_session *best;\n" in values and "polyglue_result outcome; /* result of demo_session, or the error demo_mode */" in values
    assert "polyglue_list history; /* list of result of void, or the error demo_mode */" in values
    assert "const polyglue_list *ids; /* list of polyglue_uuid */" in values and "#include <polyglue/uuid.h>" in values

    # A result that borrows memory has an owner, which the caller clears.
    assert "/* names: set of uint8_t, result: result of demo_session, or the error demo_mode */" in login
    assert "demo_login_end(demo_login_ref self, polyglue_result *result, polyglue_token *owner, polyglue_error_details **details);" in login

    assert "std::map<std::string, std::vector<std::optional<std::int32_t>>> counts;" in cpp and "std::set<Mode> modes;" in cpp
    assert "polyglue::Result<Session, Mode> outcome;" in cpp and "std::vector<polyglue::Result<void, Mode>> history;" in cpp and "std::optional<std::vector<polyglue::Uuid>> ids;" in cpp
    assert "virtual polyglue::Result<void, std::string> end() = 0;" in text(output / "cpp/demo/Login.hpp")


def test_result_specializations_share_one_type_and_track_payload_shape(tmp_path):
    source = "record Session { id: string; } enum Fault { Invalid = 1 } interface Login { async start(): Result<Session, Fault>; resume(): Result<Session, Fault>; end(): Result<void, Fault>; }"
    plan = Compiler.from_file(project(tmp_path / "original", source)).validate("cpp")
    start, resume, end = plan.interfaces[0].operations
    updated = Compiler.from_file(project(tmp_path / "other", source.replace("Invalid = 1", "Invalid = 2"))).validate("cpp")

    assert len(plan.results) == 2 and start.result is resume.result and start.result is not end.result
    assert updated.interfaces[0].operations[0].result.c_name == start.result.c_name
    assert updated.interfaces[0].contract != plan.interfaces[0].contract


def test_variants_in_c_and_cpp(tmp_path):
    source = "record Item { id: int32; } variant Reply { Text: string; Ratio: float64; Item: Item; Many: list<Reply>; Nothing; } interface Service { reply(value: Reply): Reply; }"
    output = generated(tmp_path, source, "c")
    header = text(output / "c/demo/reply.h")
    cpp = text(output / "cpp/demo/Reply.hpp")

    assert "typedef struct demo_reply {\n    uint32_t tag;\n    const void *value;\n} demo_reply;" in header
    assert "#define DEMO_REPLY_TEXT 0u /* polyglue_bytes_view */" in header and "#define DEMO_REPLY_MANY 3u /* list of demo_reply */" in header and "#define DEMO_REPLY_NOTHING 4u\n" in header
    assert "    struct Nothing {\n        bool operator==(const Nothing&) const = default;\n    };" in cpp and "std::variant<Text, Ratio, Item, Many, Nothing> value;" in cpp

    # A case hides the record with its name, so the case names the record in full.
    assert "    struct Item {\n        demo::Item value;" in cpp
    # A case that holds a floating-point number compares it by the rule of the support.
    assert "polyglue::Equality::same(*this, other, &Ratio::value)" in cpp


def test_an_optional_record_is_a_layout_that_the_contract_tracks(tmp_path):
    source = "record Filter { value: optional<Reading>; } record Reading { value: int32; } interface Service { async read(input: Filter): optional<Reading>; }"
    original = Compiler.from_file(project(tmp_path / "original", source)).validate("c")
    changed = Compiler.from_file(project(tmp_path / "changed", source.replace("int32", "uint32"))).validate("c")

    assert [option.optional_payload for option in original.optionals] == [next(record.type for record in original.records if record.type.c_name == "demo_reading")]
    assert original.optionals[0].c_name == changed.optionals[0].c_name
    assert original.interfaces[0].contract != changed.interfaces[0].contract


def test_interface_references_lower_to_owned_provider_tickets_with_mutual_contracts(tmp_path):
    source = "record Badge { label: string; owner: Greeter; } interface Greeter { greet(name: string): string; peer(): Registry; } interface Registry { wrap(greeter: Greeter): Badge; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    greeter = plan.interfaces[0].operations[1].result
    badge = plan.records[0]

    assert (greeter.c_name, greeter.interface) == ("polyglue_token", "demo_registry")
    assert badge.type.captures_tokens
    assert {item.identity for item in plan.fingerprints} == {("demo", "Badge"), ("demo", "Greeter"), ("demo", "Registry")}
    assert plan.interfaces[0].contract != plan.interfaces[1].contract


def test_callbacks_lower_to_invoke_tables_with_parameter_lifetimes(tmp_path):
    source = 'callback Progress(done: int64): bool; interface Downloader { run(progress: Progress): void; keep(@ownership("retained") progress: Progress): void; }'
    compiler = Compiler.from_file(project(tmp_path, source))
    plan = compiler.validate("cpp")
    downloader, progress = plan.interfaces

    assert (progress.c_name, progress.callback, [operation.function for operation in progress.operations]) == ("demo_progress", True, ["demo_progress_invoke"])
    assert [operation.arguments[0].type.lifetime for operation in downloader.operations] == ["scoped", "retained"]
    assert len({item.semantic for item in plan.fingerprints}) == 2


def test_callbacks_in_c_and_cpp(tmp_path):
    source = 'callback Step(index: int32): int32; async callback Ask(question: string): string; record Job { step: Step; later: optional<Step>; } interface Maker { run(job: Job, @ownership("retained") step: Step): list<Step>; async ask(ask: Ask): Step; }'
    output = generated(tmp_path, source, "c")
    step = text(output / "c/demo/step.h")
    ask = text(output / "c/demo/ask.h")

    assert "typedef polyglue_status (*demo_step)(void *cookie, int32_t index, polyglue_reply *reply, polyglue_error_details **details);" in step
    assert "polyglue_status demo_step_implement(demo_step function, void *cookie, polyglue_destroy destroy, const polyglue_token *scope, demo_step_ref *callback, polyglue_error_details **details);" in step
    assert "polyglue_status demo_step_call(demo_step_ref self, int32_t index, int32_t *result, polyglue_error_details **details);" in step
    assert "polyglue_bytes_view question, polyglue_completion completion," in ask and "demo_ask_call(demo_ask_ref self, polyglue_bytes_view question, polyglue_token *operation," in ask
    assert "    demo_step_ref step;\n    const demo_step_ref *later;\n" in text(output / "c/demo/job.h")

    assert "using Step = std::function<std::int32_t(std::int32_t)>;" in text(output / "cpp/demo/Step.hpp")
    assert "#include <polyglue/async-callback.hpp>" in text(output / "cpp/demo/Ask.hpp") and "using Ask = polyglue::AsyncCallback<std::string(std::string)>;" in text(output / "cpp/demo/Ask.hpp")
    assert "#include <demo/Step.hpp>" in text(output / "cpp/demo/Job.hpp")

    # The bridge knows the position of a callback that the implementation may keep.
    assert 'Method<"demo.Maker.run", &demo::Maker::run, 1>' in text(output / "bridge/common/demo/Maker.hpp")
    assert not (output / "bridge/common/demo/Step.hpp").exists() and (output / "c/internal/demo/step.cpp").is_file()


NAMING = "targets:\n  c: {}\n  cpp:\n    naming:\n      types: {suffix: Model}\n      interfaces: {prefix: I, suffix: ''}\n      methods: snake_case\n      async_methods: {case: PascalCase, suffix: Async}\n      fields: snake_case\n      parameters: snake_case\n      enum_values: SCREAMING_SNAKE_CASE\n      constants: {case: PascalCase, prefix: k}\n"


def test_cpp_naming_changes_public_names_and_keeps_the_c_api(tmp_path):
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
    assert (plan.constants[0].c_name, plan.constants[0].cpp_name) == ("DEMO_MAX_USERS", "kMaxUsers")
    assert [item.abi for item in plan.fingerprints] == [item.abi for item in plain.validate("cpp").fingerprints]
    assert all(left.public != right.public for left, right in zip(plan.fingerprints, plain.validate("cpp").fingerprints, strict=True))

    plain.generate("c", tmp_path / "plain-out")
    named.generate("c", tmp_path / "named-out")
    assert read_api(tmp_path / "plain-out", "demo") == read_api(tmp_path / "named-out", "demo")
    # The file of a declaration has its C++ name.
    assert "polyglue::Future<std::int32_t> LoadAllAsync();" in text(tmp_path / "named-out/cpp/demo/IStore.hpp") and (tmp_path / "named-out/cpp/demo/UserProfileModel.hpp").is_file()


# A member hides the type it shares its name with, so the type is written with its namespace.
def test_a_type_that_a_member_hides_keeps_its_namespace(tmp_path):
    config = project(tmp_path / "module", "enum Size { Small = 1 } record Item { size: Size; } interface Shop { item(): Item; }")
    config.write_text(text(config) + "targets: {cpp: {naming: {fields: PascalCase}}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert "demo::Size Size{};" in text(tmp_path / "out/cpp/demo/Item.hpp")
    assert "virtual Item item() = 0;" in text(tmp_path / "out/cpp/demo/Shop.hpp")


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


# A flags class has functions of its own, which a member with the same name would hide.
@pytest.mark.parametrize("member", ["Bits", "FromBits"])
def test_a_member_of_flags_never_hides_the_functions_of_the_class(tmp_path, member):
    config = project(tmp_path, f"flags Access {{ {member} = 1 }}")
    config.write_text(text(config) + "targets: {cpp: {naming: {enum_values: camelCase}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=f"Native identifier collision: {member[0].lower()}{member[1:]}"):
        Compiler.from_file(config).validate("cpp")


def test_the_folder_of_a_module_follows_its_dotted_name(tmp_path):
    compiler = Compiler.from_file(project(tmp_path, SOURCE, "app.async_store"))

    assert compiler.generate("c", tmp_path / "c") == tuple(name.replace("demo", "app/async-store") for name in C_FILES)
    assert "#include <app/async-store/inner.h>\n" in text(tmp_path / "c/c/app/async-store/outer.h")
    assert "#ifndef APP_ASYNC_STORE_OUTER_H\n" in text(tmp_path / "c/c/app/async-store/outer.h")
    assert "#include <bridge/common/app/async-store/Store.hpp>\n" in text(tmp_path / "c/bridge/common/app/async-store/Store.cpp")
    assert "namespace app::async_store {" in text(tmp_path / "c/cpp/app/async-store/Store.hpp")


# A module named after its main interface says the name once in C, unless an operation would then take the name of another declaration. A type keeps both names, because C++ would mix it up with the namespace.
@pytest.mark.parametrize(
    ("module", "source", "names"),
    [
        ("shop.cart", "interface Cart { add(): void; }", ["shop_cart"]),
        ("cart", "interface Cart { add(): void; }", ["cart"]),
        ("cart", "interface Cart { item(): Item; } record Item { id: int32; }", ["cart_item", "cart_cart"]),
        ("cart", "record Cart { id: int32; }", ["cart_cart"]),
        ("cart", "callback Cart(): void;", ["cart_cart"]),
    ],
)
def test_a_module_named_after_its_interface_says_the_name_once(tmp_path, module, source, names):
    compiler = Compiler.from_file(project(tmp_path / "module", source, module))
    plan = compiler.validate("cpp")
    compiler.generate("c", tmp_path / "out")

    assert [*(record.type.c_name for record in plan.records), *(interface.c_name for interface in plan.interfaces)] == names
    assert (tmp_path / "out/c" / module.replace(".", "/") / "cart.h").is_file()


def test_importing_modules_use_the_headers_and_namespaces_of_their_dependency(tmp_path):
    domain = "record User { id: uint64; name: string; active: bool; } enum Role { Admin = 1 } flags Access { Read = 1 } interface Clock { now(): int64; }"
    repository = "import domain.User; import domain.Role; import domain.Access; import domain.Clock; record Account { owner: User; role: Role; } interface Users { find(id: uint64): User; access(values: list<Access>): list<Role>; clock(): Clock; } interface Watch : Clock { stop(): void; }"
    root = tmp_path / "layers"
    config = layered_project(root, repository)
    (root / "domain/main.idl").write_text(domain, encoding="utf-8")

    for prefix, namespace in (("dom", "app::domain"), ("identity", "core::identity")):
        (root / "domain/module.yaml").write_text(f"module: {{name: domain}}\nsources: [main.idl]\ntargets:\n  c: {{prefix: {prefix}}}\n  cpp: {{namespace: {namespace}}}\n", encoding="utf-8")
        output = tmp_path / prefix
        Compiler.from_file(config).generate("c", output, module=("repository",))
        account = text(output / "c/repository/account.h")
        users = text(output / "cpp/repository/Users.hpp")

        assert "#include <domain/user.h>\n" in account and "#include <domain/role.h>\n" in account and f"{prefix}_user owner;" in account
        assert "#include <domain/clock.h>\n" in text(output / "c/repository/users.h")
        assert "#include <domain/User.hpp>\n" in text(output / "cpp/repository/Account.hpp") and f"{namespace}::User owner;" in text(output / "cpp/repository/Account.hpp")
        assert f"virtual std::vector<{namespace}::Role> access(std::vector<{namespace}::Access> values) = 0;" in users
        # A forward declaration is enough for an interface, and the bridge of a base comes from its module.
        assert f"namespace {namespace} {{\n\nclass Clock;\n\n}}  // namespace {namespace}\n" in users and "#include <domain/Clock.hpp>" not in users
        assert f"class Watch : public {namespace}::Clock {{" in text(output / "cpp/repository/Watch.hpp") and "#include <domain/Clock.hpp>" in text(output / "cpp/repository/Watch.hpp")
        assert "#include <bridge/common/domain/Clock.hpp>" in text(output / "bridge/common/repository/Watch.hpp") and f"struct WatchMethods : {namespace}::bridge::ClockMethods {{" in text(output / "bridge/common/repository/Watch.hpp")
        # The importing module writes no file of its dependency.
        assert not (output / "cpp/domain").exists() and not (output / "c/domain").exists()


def test_diamond_dependencies_are_included_through_each_path(tmp_path):
    modules = {"base": ("record Id { value: uint64; }", []), "left": ("import base.Id; record Left { id: Id; }", ["base"]), "right": ("import base.Id; record Right { id: Id; }", ["base"]), "top": ("import left.Left; import right.Right; interface Join { pair(left: Left, right: Right): bool; }", ["left", "right"])}

    for name, (source, dependencies) in modules.items():
        project(tmp_path / name, source, name)
        edges = "".join(f"  {dependency}: {{path: ../{dependency}/module.yaml}}\n" for dependency in dependencies)
        (tmp_path / name / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [main.idl]\n" + (f"dependencies:\n{edges}" if edges else ""), encoding="utf-8")

    Compiler.from_file(tmp_path / "top/module.yaml").generate("c", tmp_path / "out")
    header = text(tmp_path / "out/c/top/join.h")

    assert "#include <left/left.h>\n" in header and "#include <right/right.h>\n" in header
    assert "left_left left, right_right right" in header


def test_streams_lower_each_element_once_as_a_snapshot(tmp_path):
    source = "record Post { title: string; } interface Feed { titles(): Stream<string>; posts(): Stream<Post>; batches(): Stream<list<int32>>; more(): Stream<string>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert [stream.stream for stream in plan.streams] == ["demo_stream_string", "demo_stream_post", "demo_stream_list_int32"]
    assert "demo_list_int32" in {item.c_name for item in plan.arrays}


@pytest.mark.parametrize("operation", ["run(values: map<string, Result<int32, string>>): void;", "run(): Stream<Result<int32, string>>;", "run(): Result<Result<int32, string>, string>;", "run(page: Page<Result<int32, string>>): void;"])
def test_results_in_other_positions_fail_with_a_clear_error(tmp_path, operation):
    source = f"record Page<T> {{ item: T; }} interface Sensor +cpp {{ {operation} }}"

    with pytest.raises(SemanticError, match="A Result crosses only as a parameter") as raised:
        Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


def test_streams_reject_callback_elements(tmp_path):
    source = "callback Tick(value: int32): void; interface Sensor { readings(): Stream<Tick>; }"

    with pytest.raises(SemanticError, match="Stream elements with callbacks are not implemented"):
        Compiler.from_file(project(tmp_path, source)).validate("cpp")


def test_buffers_lower_to_views_and_shared_references(tmp_path):
    source = "record Frame { width: int32; pixels: DataRef; } interface Processor { checksum(data: DataView): uint32; invert(data: MutableDataView): void; frame(pixels: DataRef): Frame; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    checksum, invert, frame = plan.interfaces[0].operations

    assert [checksum.arguments[0].type.c_name, invert.arguments[0].type.c_name, frame.arguments[0].type.c_name] == ["polyglue_bytes_view", "polyglue_mutable_bytes_view", "polyglue_token"]
    assert plan.records[0].type.captures_tokens


def test_record_lists_follow_the_layouts_they_hold(tmp_path):
    source = "record Point { x: int32; } record Shape { points: list<Point>; } interface Canvas { shapes(): list<Shape>; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [record.type.c_name for record in plan.records] == ["demo_point", "demo_shape"]


def test_variants_lower_their_cases(tmp_path):
    source = "variant Reply { Text: string; Count: int32; Other: int32; Nothing; } variant Toggle { On; Off; } interface Service { reply(toggle: Toggle): Reply; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    reply = next(record for record in plan.records if record.type.c_name == "demo_reply")

    assert [(case.logical_name, case.type.c_name) for case in reply.fields] == [("Text", "polyglue_bytes_view"), ("Count", "int32_t"), ("Other", "int32_t"), ("Nothing", "void")]
    assert next(node for node in plan.fingerprints if node.identity == ("demo", "Reply")).semantic != next(node for node in plan.fingerprints if node.identity == ("demo", "Toggle")).semantic


def test_variant_result_cases_share_the_result_codecs_of_operations(tmp_path):
    source = "enum Gap { Missing = 1 } variant Reply { Pick: Result<int32, Gap>; Nothing; } interface Service { reply(reply: Reply): Reply; pick(): Result<int32, Gap>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    reply = next(record for record in plan.records if record.type.c_name == "demo_reply")
    pick = reply.fields[0].type

    assert pick.result_arguments and [result.c_name for result in plan.results].count(pick.c_name) == 1


@pytest.mark.parametrize(("source", "target", "message"), [("variant Reply { Done: Stream<int32>; }", "kotlin", "Stream requires a direct return position"), ("variant Reply { One; One; }", "cpp", "NATIVE_NAME_COLLISION|Duplicate")])
def test_variants_reject_unsupported_payloads(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_temporal_types_lower_to_epoch_values(tmp_path):
    source = "record Event { day: date; at: timestamp; length: duration; } interface Calendar { next(day: date): date; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")

    assert [(field.type.c_name, field.type.temporal) for field in plan.records[0].fields] == [("polyglue_date", "date"), ("polyglue_timestamp", "timestamp"), ("polyglue_duration", "duration")]


# A list of dates, times, uuid values, sets or maps packs each element in place, as a list of records does.
def test_packed_value_lists_lower_like_record_lists(tmp_path):
    source = "record Week { days: list<date>; ids: optional<list<uuid>>; } interface Calendar { group(rows: list<map<string, int32>>): list<set<int32>>; week(): Week; }"
    plan = Compiler.from_file(project(tmp_path / "plain", source)).validate("cpp")
    days, ids = (field.type for field in plan.records[0].fields)

    assert (days.c_name, days.record_element.temporal) == ("demo_list_date", "date")
    assert ids.optional_payload.record_element.uuid
    assert plan.interfaces[0].operations[0].result.record_element.set_key.c_name == "int32_t"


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


def test_an_interface_inherits_its_base_in_c_and_cpp(tmp_path):
    source = "interface Dog : Animal { bark(): int32; name(): int32; } interface Animal : Named { async legs(): int32; } interface Named { name(): int32; } interface Other { run(): void; }"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    interfaces = {interface.cpp_name: interface for interface in plan.interfaces}
    names = [interface.cpp_name for interface in plan.interfaces]
    nodes = {node.identity: node for node in plan.fingerprints}

    assert names.index("Named") < names.index("Animal") < names.index("Dog")
    assert [operation.cpp_name for operation in interfaces["Dog"].operations] == ["bark"] and [ancestor.cpp_name for ancestor in interfaces["Dog"].ancestors] == ["Animal", "Named"]
    # An interface that inherits an async operation is async itself.
    assert interfaces["Dog"].has_async and not interfaces["Named"].has_async
    assert nodes[("demo", "Dog")].abi != nodes[("demo", "Other")].abi and interfaces["Other"].ancestors == ()

    compiler.generate("c", tmp_path / "out")
    dog = text(tmp_path / "out/cpp/demo/Dog.hpp")
    header = text(tmp_path / "out/c/demo/dog.h")
    table = header[header.index("typedef struct demo_dog_table {") : header.index("} demo_dog_table;")]
    proxy = text(tmp_path / "out/bridge/common/demo/Dog.cpp")

    assert "class Dog : public Animal {" in dog and "~Dog() override;" in dog and "Dog::~Dog() = default;" in proxy
    # The table has the functions of the bases first, so its header needs what they need.
    assert re.findall(r"\(\*(\w+)\)", table) == ["name", "legs", "bark"] and "#include <polyglue/async.h>" in header
    # An inherited operation is called through its own interface.
    assert "polyglue_status demo_dog_bark(" in header and "demo_dog_name(" not in header
    assert re.findall(r"DogMethods::(\w+)>", proxy) == ["Name", "Legs", "Bark"]
    assert "struct DogMethods : AnimalMethods {" in text(tmp_path / "out/bridge/common/demo/Dog.hpp") and "using Base = demo::Animal;" in text(tmp_path / "out/bridge/common/demo/Dog.hpp")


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
    /// A page.
    record Page<T> { items: list<T>; total: int32 = 0; next: optional<Pair<T, int32>>; }
    record User { id: int32; }
    record Pair<A, B> { first: A; second: B; }
    specialize Page<User> as UserPage;
    private specialize Pair<int32, User> as Hidden;
    record Holder { page: UserPage; nested: Page<Page<int32>>; pairs: list<Pair<User, int32>>; maybe: optional<Pair<int32, User>>; deep: Page<UserPage>; grouped: Pair<list<User>, int32>; }
    interface Service { load(): Page<string>; share(): Pair<DataRef, int32>; }
    """
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    records = {record.type.c_name: record for record in plan.records}
    holder = records["demo_holder"]

    assert {"demo_page_user", "demo_page_page_int32", "demo_page_int32", "demo_pair_user_int32", "demo_pair_int32_user", "demo_page_string", "demo_pair_data_ref_int32"} <= records.keys()
    assert [field.type.c_name for field in holder.fields[:2]] == ["demo_page_user", "demo_page_page_int32"]
    assert records["demo_page_user"].fields[1].default.payload == 0
    assert plan.templates == (("Page", ("T",)), ("Pair", ("A", "B"))) and [(alias.c_name, alias.cpp_name) for alias in plan.aliases] == [("demo_user_page", "UserPage")]
    assert ("demo", "demo.Page<demo.User>") in {node.identity for node in plan.fingerprints} and ("demo", "UserPage") not in {node.identity for node in plan.fingerprints}

    compiler.generate("c", tmp_path / "out")
    page = text(tmp_path / "out/cpp/demo/Page.hpp")
    held = text(tmp_path / "out/cpp/demo/Holder.hpp")

    # C++ has one template for all its instances, and C one struct for each.
    assert "template <typename T>\nstruct Page {\n    std::vector<T> items;\n    std::int32_t total = 0;\n    std::optional<Pair<T, std::int32_t>> next;\n" in page
    assert "Page<User> page;" in held and "Page<Page<std::int32_t>> nested;" in held and "Pair<std::vector<User>, std::int32_t> grouped;" in held
    assert "using UserPage = Page<User>;" in text(tmp_path / "out/cpp/demo/UserPage.hpp") and "typedef demo_page_user demo_user_page;" in text(tmp_path / "out/c/demo/user-page.h")
    assert not (tmp_path / "out/cpp/demo/Hidden.hpp").exists() and not (tmp_path / "out/c/demo/hidden.h").exists()
    assert "template <typename A, typename B>\nstruct polyglue::bridge::Record<demo::Pair<A, B>> : Members<&demo::Pair<A, B>::first, &demo::Pair<A, B>::second> {};" in text(tmp_path / "out/bridge/common/demo/module-types.hpp")
    assert "struct polyglue::c::Convert<demo::Page<demo::User>> : ConvertRecord<demo::Page<demo::User>, demo_page_user," in text(tmp_path / "out/c/internal/demo/module-types.hpp")


def generic_modules(root: Path, base: str, consumer: str) -> Path:
    root.mkdir()
    project(root / "base", base, "base")
    project(root / "consumer", consumer, "consumer")
    (root / "consumer" / "module.yaml").write_text("module: {name: consumer}\nsources: [main.idl]\ndependencies: {base: {path: ../base/module.yaml}}\n", encoding="utf-8")
    return root


# A generic record can use its parameter in every container.
def test_a_generic_record_uses_its_parameter_in_containers(tmp_path):
    source = "record Index<K, V> { keys: set<K>; values: map<K, list<V>>; first: Result<V, string>; related: list<Index<K, V>>; } interface Service { find(): Index<string, int32>; }"
    output = generated(tmp_path, source, "c")
    header = text(output / "cpp/demo/Index.hpp")

    assert "    std::set<K> keys;\n    std::map<K, std::vector<V>> values;\n    polyglue::Result<V, std::string> first;\n    std::vector<Index<K, V>> related;\n" in header
    assert "polyglue_map values; /* map of polyglue_bytes_view to list of int32_t */" in text(output / "c/demo/index-string-int32.h")


def test_an_importing_module_uses_the_instance_its_dependency_owns(tmp_path):
    root = generic_modules(tmp_path / "modules", "record Box<T> { item: T; } specialize Box<int32> as IntBox;", "import base.Box; interface Shop { swap(box: Box<int32>): Box<int32>; }")
    analysis, manifests, _ = load_source_config(root / "consumer" / "module.yaml")
    c_prefixes = {name: manifest.c_prefix for name, manifest in manifests.items()}
    plan = lower_native(analysis, SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0), "cpp", ("consumer",), c_prefixes)
    imported = plan.imports[0]

    # The consumer generates no copy: the instance and its specialize name come from the module that owns them.
    assert plan.records == () and [native_type.c_name for native_type in imported.types] == ["base_box_int32"]
    assert [alias.cpp_name for alias in imported.aliases] == ["IntBox"]
    assert InstanceNaming.plan(plan).interfaces[0].operations[0].result.cpp_name == "IntBox"


def test_a_specialize_must_be_reachable_from_every_use(tmp_path):
    root = generic_modules(tmp_path / "modules", "record Box<T> { item: T; } record Holder { box: Box<int32>; }", "import base.Box; specialize Box<int32> as IntBox;")

    with pytest.raises(SemanticError, match="consumer specializes base.Box<int32>, but base uses it without depending on consumer") as error:
        load_source_config(root / "consumer" / "module.yaml")

    assert error.value.diagnostic.code == "GENERIC_OWNER"


def test_a_module_uses_a_generic_record_of_another_module_in_its_namespace(tmp_path):
    root = tmp_path / "modules"
    root.mkdir()
    project(root / "base", "record Box<T> { item: T; }", "base")
    project(root / "consumer", "import base.Box; record User { id: int32; } specialize Box<User> as UserBox;", "consumer")
    (root / "base" / "module.yaml").write_text("module: {name: base}\nsources: [main.idl]\ntargets: {cpp: {namespace: app::base}}\n", encoding="utf-8")
    (root / "consumer" / "module.yaml").write_text("module: {name: consumer}\nsources: [main.idl]\ndependencies: {base: {path: ../base/module.yaml}}\ntargets: {cpp: {namespace: app::consumer}}\n", encoding="utf-8")
    base = Compiler.from_file(root / "base" / "module.yaml").generate("c", tmp_path / "base")
    consumer = Compiler.from_file(root / "consumer" / "module.yaml").generate("c", tmp_path / "consumer")
    alias = text(tmp_path / "consumer/cpp/consumer/UserBox.hpp")

    # The template belongs to the module that defines it, and the struct of an instance to the module that specializes it.
    assert base == ("cpp/base/Box.hpp", "bridge/common/base/module-types.hpp") and "c/consumer/box-user.h" in consumer and "cpp/consumer/Box.hpp" not in consumer
    assert "#include <base/Box.hpp>\n" in alias and "using UserBox = app::base::Box<User>;" in alias
    assert "#include <bridge/common/base/module-types.hpp>\n" in text(tmp_path / "consumer/c/internal/consumer/module-types.hpp")


def test_a_c_name_replaces_a_keyword_on_the_c_target(tmp_path):
    source = 'interface Store +cpp { static open(): Store; @c.name("remove") @cpp.name("remove") async delete(id: int64): bool; }'
    c = Compiler.from_file(project(tmp_path / "c", source)).validate("c")
    operation = c.interfaces[0].operations[0]

    assert (operation.c_name, operation.cpp_name) == ("remove", "remove")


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
    assert [(item.type.c_name, item.type.cpp_name) for item in c.records if not item.type.variant] == [("demo_account", "account")]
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
    source = 'interface Session { id(): int32; } enum Mode { On = 1 } record User { id: int32; } interface Service { find(id: uint64): int32; find(user: User, mode: optional<Mode>): int32; find(session: Session, data: DataView): int32; find(outcome: Result<User, string>): int32; find(outcome: Result<Mode, string>): int32; find(): int32; @c.name("lookup") find(name: string): int32; other(): void; }'
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    service = next(interface for interface in plan.interfaces if interface.cpp_name == "Service")

    assert [operation.c_name for operation in service.operations] == ["findUint64", "findUserOptionalMode", "findSessionDataview", "findResult4UserString", "findResult4ModeString", "findVoid", "lookup", "other"]
    assert {operation.cpp_name for operation in service.operations} == {"find", "other"} and service.operations[0].function == "demo_service_find_uint64"


# The base keeps its C name when a derived interface overloads its operation, and C++ brings the hidden base overloads back into scope.
def test_an_inherited_overload_gets_its_own_c_name_and_keeps_the_base_in_scope(tmp_path):
    source = 'interface Animal { name(): string; @c.name("lookup") find(): int32; async light(minutes: int32): int32; } interface Dog : Animal { name(formal: bool): string; find(id: int32): int32; async light(minutes: int32, dimmed: bool): int32; }'
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    dog = compiler.validate("cpp").interfaces[1]
    compiler.generate("cpp", tmp_path / "out")
    header = text(tmp_path / "out/cpp/demo/Dog.hpp")

    assert [operation.function for operation in (*dog.operations, *dog.ancestors[0].operations)] == ["demo_dog_name_bool", "demo_dog_find_int32", "demo_dog_light_int32_bool", "demo_animal_name", "demo_animal_lookup", "demo_animal_light"]
    assert dog.ancestors[0].inherited_overloads == () and "    using Animal::find;\n    using Animal::light;\n    using Animal::name;\n" in header
    # Each description has the name its own interface gives it, so a derived class finds the one of its base.
    assert re.findall(r"DogMethods::(\w+)>", text(tmp_path / "out/bridge/common/demo/Dog.cpp")) == ["Name", "Find", "Light", "NameBool", "FindInt32", "LightInt32Bool"]
    assert 'using FindInt32 = polyglue::bridge::Method<"demo.Dog.find", static_cast<std::int32_t (demo::Dog::*)(std::int32_t)>(&demo::Dog::find)>;' in text(tmp_path / "out/bridge/common/demo/Dog.hpp")


# The C table of a derived interface has the functions of its base, so their names never repeat.
def test_a_derived_operation_never_takes_the_c_name_of_an_inherited_one(tmp_path):
    source = 'interface Animal { name(): string; } interface Dog : Animal { @c.name("name") @cpp.name("title") title(): string; }'

    with pytest.raises(SemanticError, match="Native identifier collision: name") as raised:
        Compiler.from_file(project(tmp_path, source)).validate("cpp")

    assert raised.value.code == "NATIVE_NAME_COLLISION"


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Service { find(id: int32): int32; find(name: string): int32; }", "wasm", "Overloaded operation find needs @javascript.name on every overload for the wasm target"),
        ("interface Service { find(id: int32): int32; find(name: string): int32; }", "python", "Overloaded operation find needs @python.name on every overload for the python target"),
        ("callback First(): void; callback Second(): void; interface Service { run(done: First): void; run(done: Second): void; }", "cpp", "Native identifier collision: run"),
        ('interface Service { find(id: int32): int32; @c.name("find_int32") lookup(): int32; find(name: string): int32; }', "c", "Native identifier collision: find_int32"),
        ("callback First(): void; callback Second(): void; interface Parent { run(done: First): void; } interface Child : Parent { run(done: Second): void; }", "cpp", "Native identifier collision: run"),
        ("interface Service { run(bits: list<bool>): void; run(bits: array<bool>): void; }", "cpp", "Native identifier collision: run"),
        ("interface Service { run(data: bytes): void; run(data: list<uint8>): void; }", "cpp", "Native identifier collision: run"),
        ("interface Parent { find(id: int32): int32; } interface Child : Parent { find(name: string): int32; }", "dart", "Overloaded operation find needs @dart.name on every overload for the dart target"),
        ('interface Parent { find(id: int32): int32; } interface Child : Parent { @dart.name("find") find(name: string): int32; }', "dart", "Native identifier collision: find"),
    ],
)
def test_overloads_reject_unsupported_targets_and_colliding_mappings(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path, source)).validate(target)


def test_interface_references_cross_optionals_results_and_lists(tmp_path):
    source = "interface Greeter { greet(): int32; } enum Failure { Missing = 1 } record Slot { greeter: optional<Greeter>; team: list<Greeter>; } interface Registry { find(): optional<Greeter>; load(): Result<Greeter, Failure>; all(slot: Slot): list<Greeter>; }"
    plan = Compiler.from_file(project(tmp_path, source)).validate("cpp")
    registry = next(interface for interface in plan.interfaces if interface.cpp_name == "Registry")
    find, load, all_greeters = registry.operations

    assert (find.result.c_name, find.result.captures_tokens) == ("demo_optional_greeter", True)
    assert (load.result.c_name, load.result.captures_tokens) == ("demo_result_7_greeter_failure", True)
    assert (all_greeters.result.c_name, all_greeters.result.record_element.interface, all_greeters.result.captures_tokens) == ("demo_list_greeter", "demo_greeter", True)
    assert plan.records[0].type.captures_tokens


def test_data_refs_and_views_in_c_and_cpp(tmp_path):
    source = "enum Failure { Missing = 1 } record Page { cover: optional<DataRef>; chunks: list<DataRef>; } interface Archive { find(): optional<DataRef>; load(): Result<DataRef, Failure>; echo(page: optional<Page>): list<DataRef>; read(data: DataView, into: MutableDataView): DataRef; }"
    compiler = Compiler.from_file(project(tmp_path / "input", source))
    plan = compiler.validate("cpp")
    compiler.generate("c", tmp_path / "out")
    header = text(tmp_path / "out/c/demo/archive.h")
    cpp = text(tmp_path / "out/cpp/demo/Archive.hpp")

    assert [operation.result.c_name for operation in plan.interfaces[0].operations] == ["demo_optional_data_ref", "demo_result_8_data_ref_failure", "demo_list_data_ref", "polyglue_token"]
    assert all(operation.result.captures_tokens for operation in plan.interfaces[0].operations)
    assert "demo_archive_read(demo_archive_ref self, polyglue_bytes_view data, polyglue_mutable_bytes_view into, polyglue_data_ref *result, polyglue_error_details **details);" in header
    assert "    const polyglue_data_ref *cover;\n    polyglue_list chunks; /* list of polyglue_data_ref */\n" in text(tmp_path / "out/c/demo/page.h")
    assert "virtual polyglue::DataRef read(std::span<const std::uint8_t> data, std::span<std::uint8_t> into) = 0;" in cpp and "#include <polyglue/data-ref.hpp>" in cpp and "#include <span>" in cpp


def test_nested_collections_and_optional_elements_order_their_element_layouts(tmp_path):
    source = "record Board { scores: list<optional<int32>>; rounds: list<list<int32>>; teams: list<list<Player>>; best: optional<Player>; } record Player { name: string; } interface League { grid(): list<list<int32>>; }"
    plan = Compiler.from_file(project(tmp_path / "cpp", source)).validate("cpp")
    board = next(record for record in plan.records if record.type.c_name == "demo_board")

    assert [field.type.c_name for field in board.fields] == ["demo_list_optional_int32", "demo_list_list_int32", "demo_list_list_player", "demo_optional_player"]
    assert [record.type.c_name for record in plan.records] == ["demo_player", "demo_board"]


def test_sets_and_maps_lower_distinct_key_arrays(tmp_path):
    source = "enum Mode { On = 1 } record Item { tags: set<string>; } record Stock { counts: map<string, int32>; items: map<uint64, Item>; modes: set<Mode>; } interface Inventory { group(names: set<bool>): map<Mode, list<string>>; }"
    plan = Compiler.from_file(project(tmp_path / "input", source)).validate("cpp")
    stock = next(record for record in plan.records if record.type.c_name == "demo_stock")

    assert [field.type.c_name for field in stock.fields] == ["demo_map_6_string_int32", "demo_map_6_uint64_item", "demo_set_mode"]
    assert stock.fields[1].type.map_value.c_name == "demo_item" and not stock.fields[2].type.record


# An async start retains a callback argument until execution ends.
def test_async_operations_take_callbacks(tmp_path):
    source = "callback Done(): void; interface Broker { async run(done: Done): void; }"
    output = tmp_path / "out"
    compiler = Compiler.from_file(project(tmp_path / "callback", source))
    compiler.generate("swift", output)
    swift = swift_text(output)
    # The operation outlives the call that starts it, so the Swift closure escapes.
    assert "done: @escaping Done) async throws" in swift
    assert "DoneBridge.write(done, memory)" in swift


@pytest.mark.parametrize(
    ("target", "expected"),
    [
        ("kotlin", ("std::tuple<demo::kotlin::Step, std::optional<demo::kotlin::Step>>", "val step: Step,")),
        ("java", ("std::tuple<demo::java::Step, std::optional<demo::java::Step>>", "public record Job(Step step, Step later) {}")),
        ("swift", ("public var step: Step", "StepBridge.read(value.step)", "Bridge.Optional<StepBridge>.write(value.later, memory)")),
        ("python", ("using Types = TypeList<demo::python::Step, std::optional<demo::python::Step>>;",)),
        ("csharp", ("reader.ReadStep()", "writer.Write(value.Step);")),
        ("objc", ("using Types = std::tuple<demo::objc::Step, std::optional<demo::objc::Step>>;", "@property (nonatomic, readonly, copy) DemoStep step;")),
        ("dart", ("const [StepCodec(), OptionalCodec(StepCodec())]", "final Step step;")),
    ],
)
def test_a_value_hands_its_callbacks_to_its_reader_on_every_target(tmp_path, target, expected):
    source = "callback Step(index: int32): int32; record Job { step: Step; later: optional<Step>; } interface Maker +cpp +kotlin +java +swift +python +csharp +objc +dart +js { run(job: Job): int32; job(): Job; }"
    output = tmp_path / "generated"
    Compiler.from_file(project(tmp_path, source)).generate(target, output)
    generated = "\n".join(path.read_text(encoding="utf-8") for path in output.rglob("*") if path.is_file() and path.suffix not in {".png", ".a"})

    # A caller adopts the callbacks a returned value holds and lends its own for the call, and an implementation retains the ones it receives and transfers the ones it returns.
    assert all(snippet in generated for snippet in expected)


@pytest.mark.parametrize("operation", ["async make(): Step;", "async load(step: optional<Step>): void;", "async steps(): list<Step>;", "async pack(crate: optional<Crate>): void;"])
def test_async_operations_hold_every_callback_position_on_every_target(tmp_path, operation):
    compiler = Compiler.from_file(project(tmp_path, f"callback Step(): void; record Box {{ step: Step; }} record Crate {{ boxes: list<Box>; }} interface Maker +cpp {{ {operation} }}"))

    for target in ("cpp", "csharp", "dart", "java", "kotlin", "objc", "python", "swift", "wasm"):
        compiler.validate(target)


def test_the_bridge_names_an_interface_by_its_logical_identity(tmp_path):
    source = '@cpp.name("Sensor") @c.name("probe") interface Device { @cpp.name("title") name(): int32; }'
    output = generated(tmp_path, source, "c")
    bridge = text(output / "bridge/common/demo/Sensor.hpp")

    assert 'using Title = polyglue::bridge::Method<"demo.Device.name", &demo::Sensor::title>;' in bridge and 'name = "demo.Device";' in bridge
    assert re.search(r'Contract contract = "[0-9a-f]{64}";', bridge)
    assert "demo_probe_name(demo_probe_ref self" in text(output / "c/demo/probe.h")


# A record that holds a capability at any depth, even through a recursive list, keeps capability identity, so only value records get structural equality. A record with a floating-point number compares it by the rule of the support, and any other one leaves the comparison to the compiler.
def test_only_records_without_capabilities_get_cpp_equality(tmp_path):
    source = "interface Painter { paint(): void; } record Point { x: float64; } record Name { text: string; } record Tree { children: list<Tree>; } record Canvas { painter: optional<Painter>; } record Node { children: list<Node>; painter: Painter; } record Frame { data: DataRef; } variant Shape { Dot: Point; Painter: Painter; }"
    output = generated(tmp_path, source)
    files = {path.stem: text(path) for path in (output / "cpp/demo").iterdir()}

    assert "bool operator==(const Point& other) const { return polyglue::Equality::same(*this, other, &Point::x); }" in files["Point"] and "#include <polyglue/equality.hpp>" in files["Point"]
    assert "bool operator==(const Name&) const = default;" in files["Name"] and "equality.hpp" not in files["Name"]
    # A defaulted comparison of a record that reaches itself would be checked before the record is complete.
    assert "polyglue::Equality::same(*this, other, &Tree::children)" in files["Tree"]
    assert not any("operator==" in files[name] for name in ("Canvas", "Node", "Frame", "Shape"))


# The bridge that Dart, C# and WebAssembly share, rendered without the files of one of those languages.
def shared_bridge(root: Path, source: str) -> dict[str, str]:
    compiler = Compiler.from_file(project(root, source))
    _, manifests, _ = compiler.project
    environments = {language: Compiler.environment(TemplateLoader(None, compiler.config_span())) for language in ("c", "cpp")}
    files = compiler.render_native("csharp", manifests[("demo",)], environments)
    return {name: contents.decode() for name, contents in files.items() if name.startswith("bridge/wire/")}


def test_dart_csharp_and_webassembly_share_one_function_for_each_operation(tmp_path):
    files = shared_bridge(tmp_path, SOURCE.replace("reset(): void;", "async reset(changed: Changed): void;") + 'interface Clock +cpp { static now(): int64; }\ncallback Changed(@ownership("retained") again: Again): void;\nasync callback Again(): bool;\n')

    assert set(files) == {"bridge/wire/demo.cpp", "bridge/wire/demo/Store.cpp", "bridge/wire/demo/Clock.cpp", "bridge/wire/demo/Changed.cpp", "bridge/wire/demo/Again.cpp"}
    store = files["bridge/wire/demo/Store.cpp"]
    assert "demo_store_load_wire(polyglue::abi::WireCall* call) { return Function<StoreMethods::Load>::call(call); }" in store
    assert "demo_store_reset_wire(polyglue::abi::WireCall* call) { return Function<StoreMethods::Reset>::start(call); }" in store
    assert "class WireStoreHost final" in store and "HostCalls::call<bridge::StoreMethods::Load>(0, input, count)" in store
    assert "#include <bridge/common/demo/module-types.hpp>" in store
    assert "Host" not in files["bridge/wire/demo/Clock.cpp"]
    assert 'Callback<"demo.Changed", demo::Changed, 0>' in files["bridge/wire/demo/Changed.cpp"]
    assert "Again::start(call)" in files["bridge/wire/demo/Again.cpp"]


def test_the_shared_bridge_names_its_contract_and_every_implementation_of_its_languages(tmp_path):
    source = """
@dart.implementation("DartStore")
@javascript.implementation("JsStore")
@kotlin.implementation("app.KotlinStore")
interface Store { load(input: Item): Item; }
record Item { first: int32; second: int32; }
"""
    files = shared_bridge(tmp_path / "first", source)
    renamed = shared_bridge(tmp_path / "second", source.replace("first: int32; second: int32", "second: int32; first: int32"))

    # Swapped fields of one type have the same layout, so only their names tell two versions of the IDL apart.
    assert "demo_wire_contract(const std::uint8_t* digest)" in files["bridge/wire/demo.cpp"] and files["bridge/wire/demo.cpp"] != renamed["bridge/wire/demo.cpp"]
    assert re.findall(r"serviceLanguage(\w+), \"(\w+)\"", files["bridge/wire/demo/Store.cpp"]) == [("Dart", "DartStore"), ("Javascript", "JsStore")]
    assert "void demo_store_wire_key(polyglue::abi::ServiceKey* key)" in files["bridge/wire/demo/Store.cpp"]


def test_the_shared_bridge_describes_every_type_a_value_reaches(tmp_path):
    source = "enum Size { Small = 1, }\nrecord Item { size: Size; parts: list<Item>; }\nvariant Choice { One: Item; }\ninterface Shop { pick(choice: Choice): optional<Shop>; }\n"
    shop = shared_bridge(tmp_path, source)["bridge/wire/demo/Shop.cpp"]

    assert re.findall(r"#include <(\S+)>", shop) == ["polyglue/wire.hpp", "bridge/common/demo/Shop.hpp", "bridge/common/demo/module-types.hpp", "demo/Shop.hpp"]


# A reference to a base interface is cast by the key of the derived one, and a root interface is never the target of a cast.
def test_only_a_derived_interface_has_a_key_in_c(tmp_path):
    output = generated(tmp_path, "interface Clock { now(): int64; } interface Stopwatch : Clock { stop(): void; }", "c")

    assert "polyglue_service_key demo_stopwatch_key(void);" in text(output / "c/demo/stopwatch.h")
    assert "_key(" not in text(output / "c/demo/clock.h")


def test_cpp_overloads_on_sets_and_maps_differ_by_their_key_and_value_types(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text("interface Service { find(values: set<int32>): int32; find(values: set<string>): int32; find(values: map<int32, string>): int32; }", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("cpp", tmp_path / "bundle")
    header = read_api(tmp_path / "bundle", "demo", "cpp")

    assert "virtual std::int32_t find(std::set<std::int32_t> values) = 0;" in header
    assert "virtual std::int32_t find(std::set<std::string> values) = 0;" in header
    assert "virtual std::int32_t find(std::map<std::int32_t, std::string> values) = 0;" in header


# One app binary can hold the bridges of every language, and the linker keeps one body for two classes with the same name.
def test_the_bridges_of_two_languages_never_define_the_same_class(tmp_path):
    config = project(tmp_path / "input", "interface Store { count(): int32; }")
    config.write_text(text(config) + "targets: {java: {package: demo.java}, kotlin: {package: demo.kotlin}}\n", encoding="utf-8")
    compiler = Compiler.from_file(config)

    for target in ("c", "java", "kotlin", "python", "csharp", "objc"):
        compiler.generate(target, tmp_path / "out")

    sources = [path for path in (tmp_path / "out").rglob("*") if path.suffix in {".cpp", ".mm"}]
    names = [name for path in sources for name in re.findall(r"^class (\w+) final", text(path), re.MULTILINE)]

    assert sorted(names) == ["CStoreTable", "JavaStoreHost", "KotlinStoreHost", "ObjcStoreHost", "PythonStoreHost", "StoreProxy", "WireStoreHost"]


# A class of a bridge derives from a class of the support, whose name hides an equal one of the IDL inside it.
def test_a_type_named_like_a_class_of_the_support_keeps_its_namespace(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input", "interface Host { count(): int32; } interface Proxy { open(host: Host): Proxy; }"))

    for target in ("java", "python", "csharp"):
        compiler.generate(target, tmp_path / "out")

    for name in ("bridge/common/demo/Proxy.cpp", "bridge/jni/java/demo/Proxy.cpp", "python/internal/demo/Proxy.cpp", "bridge/wire/demo/Proxy.cpp"):
        assert "std::shared_ptr<demo::Proxy> open(std::shared_ptr<demo::Host> host) override" in text(tmp_path / "out" / name)


# A namespace of the support with the name of the module would hide the types of the app.
@pytest.mark.parametrize("name", ["dart", "java", "jni", "kotlin", "objc", "python", "wasm", "wire"])
def test_a_module_named_after_a_namespace_of_the_support_keeps_its_own_types(tmp_path, name):
    config = project(tmp_path / "module", "record Item { id: int32; }\ninterface Store +cpp { load(item: Item): Item; }\n", name)
    Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert f"struct polyglue::bridge::Record<::{name}::Item>" in text(tmp_path / f"out/bridge/common/{name}/module-types.hpp")


def test_a_declaration_never_replaces_the_internal_header_of_its_module(tmp_path):
    config = project(tmp_path, "record Item { id: int32; }\ninterface ModuleTypes +cpp { add(item: Item): void; }\n")
    config.write_text(config.read_text(encoding="utf-8") + "naming: {files: kebab-case}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="give the same file demo/module-types. Rename one declaration or set @cpp.name") as raised:
        Compiler.from_file(config).generate("cpp", tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME"


# The app defines the operations of an interface in C, also when the interface has no table.
def test_an_interface_in_c_with_only_static_operations_includes_what_calls_c(tmp_path):
    source = text(generated(tmp_path, "interface Clock +c { static now(): int64; }\n", "c") / "c/internal/demo/clock.cpp")

    assert "#include <polyglue/c/outcall.hpp>\n" in source and "polyglue::c::Outcall<" in source


def test_a_deprecated_callback_compiles_without_a_warning_in_the_shared_bridge(tmp_path):
    source = shared_bridge(tmp_path, '@deprecated("Use Cart.")\ncallback Listener(code: int32): void;\n')["bridge/wire/demo/Listener.cpp"]

    assert "#include <polyglue/deprecated-begin.hpp>\n" in source and source.endswith("#include <polyglue/deprecated-end.hpp>\n")


def test_the_file_that_registers_a_module_follows_the_folder_of_its_headers(tmp_path):
    config = project(tmp_path / "module", SOURCE, "shop_cart")
    Compiler.from_file(config).generate("python", tmp_path / "python")
    Compiler.from_file(config).generate("dart", tmp_path / "dart")

    assert (tmp_path / "python/python/internal/shop-cart.cpp").is_file() and (tmp_path / "dart/bridge/wire/shop-cart.cpp").is_file()
