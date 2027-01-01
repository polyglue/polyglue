import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config

SOURCE = """
@kotlin.implementation("app.KotlinClock")
@java.implementation("app.JavaLedger")
interface Clock +kotlin +java +cpp {
    now(): int64;
    async later(by: int64): int64;
}
"""


def generate(tmp_path, source: str, target: str):
    tmp_path.mkdir(parents=True, exist_ok=True)
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: shop}\nsources: [shop.idl]\ntargets:\n  cpp: {}\n  kotlin: {package: app.shop.kotlin, model_source: kotlin}\n  java: {package: app.shop}\n  swift: {}\n  objc: {prefix: Shop}\n  dart: {package: shop}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    output = tmp_path / target
    Compiler.from_file(config).generate(target, output)
    return output


def text(output, suffix: str) -> str:
    found = [path for path in output.rglob("*") if path.as_posix().endswith(suffix)]
    assert len(found) == 1, (suffix, found)
    return found[0].read_text(encoding="utf-8")


def test_swift_and_objc_bindings_create_the_named_class_on_first_use(tmp_path):
    swift = generate(tmp_path / "swift", '@swift.implementation("ShopClock")\ninterface Clock { now(): int64; }\n', "swift")
    assert "@c(shop_clock_create_swift)\npublic func shopClockCreateSwift(" in text(swift, "shop-implementations.swift")
    assert 'polyglue_service("shop.Clock"), POLYGLUE_SERVICE_LANGUAGE_SWIFT, polyglue_text("ShopClock"), shop_clock_create_swift, NULL, NULL);' in text(swift, "shop-implementations.c")

    plain = generate(tmp_path / "plain", "interface Clock { now(): int64; }\n", "swift")
    assert not (plain / "swift/implementations").exists()

    bar = generate(tmp_path / "bar", '@swift.implementation("AppBar")\n@swift.main_actor\ninterface Bar { title(): string; }\n', "swift")
    assert "MainActor.assumeIsolated { AppBar() }" in text(bar, "shop-implementations.swift")
    assert "shop_bar_create_swift, shop_on_main_thread, NULL);" in text(bar, "shop-implementations.c")

    objc = generate(tmp_path / "objc", '@objc.implementation("APPClock")\ninterface Clock { now(): int64; }\n', "objc")
    assert 'static constexpr auto implementation = "APPClock";' in text(objc, "shop-clock.mm")


def test_csharp_creates_the_named_class_on_first_use(tmp_path):
    csharp = generate(tmp_path / "csharp", '@csharp.implementation("App.ShopClock")\ninterface Clock { now(): int64; }\n', "csharp")
    assert 'Creators.Add("shop.Clock", () => ServiceRegistry.Set<Clock>(new global::App.ShopClock()));' in text(csharp, "ShopModule.cs")
    assert 'csharpClock(polyglue::abi::serviceLanguageCsharp, "App.ShopClock");' in text(csharp, "bridge/wire/shop/Clock.cpp")

    plain = generate(tmp_path / "plain", "interface Clock { now(): int64; }\n", "csharp")
    assert "Creators" not in text(plain, "ShopModule.cs") and "serviceLanguage" not in text(plain, "bridge/wire/shop/Clock.cpp")


def test_python_creates_the_named_class_on_first_use(tmp_path):
    python = generate(tmp_path / "python", '@python.implementation("app.services.ShopClock")\ninterface Clock { now(): int64; }\n', "python")
    assert 'static const polyglue::bridge::Declaration<Clock> declaredClock(polyglue::abi::serviceLanguagePython, "app.services.ShopClock");' in text(python, "python/internal/shop/Clock.cpp")


def app_package(tmp_path) -> None:
    library = tmp_path / "app/lib/services.dart"
    library.parent.mkdir(parents=True)
    library.write_text("", encoding="utf-8")
    (tmp_path / "app/pubspec.yaml").write_text("name: shop_app\n", encoding="utf-8")


def web_module(tmp_path, source: str, targets: str):
    tmp_path.mkdir(parents=True, exist_ok=True)
    app_package(tmp_path)
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets:\n{targets}", encoding="utf-8")
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_javascript_and_dart_bindings_create_the_named_class_on_first_use(tmp_path):
    source = '@javascript.implementation("JsClock")\ninterface Clock { now(): int64; }\n'
    javascript = web_module(tmp_path / "javascript", source, "  wasm: {implementations: ./shop-services.mjs}\n")
    javascript.generate("wasm", tmp_path / "javascript/wasm")
    module = text(tmp_path / "javascript/wasm", "shop.mjs")
    assert 'import * as implementations from "./shop-services.mjs";' in module
    assert 'module.implementation(Clock, "shop.Clock", implementations, "JsClock", "./shop-services.mjs");' in module

    source = '@dart.implementation("DartClock")\ninterface Clock { now(): int64; async later(by: int64): int64; }\n'
    dart = web_module(tmp_path / "dart", source, "  dart: {implementations: app/lib/services.dart}\n")
    dart.generate("dart", tmp_path / "dart/out")
    module = (tmp_path / "dart/out/dart/lib/src/internal/shop_module.dart").read_text(encoding="utf-8")
    assert "import 'package:shop_app/services.dart';" in module and ", _implementations);" in module
    assert "List<Implementation> _implementations() => [Implementation<Clock>(const ClockCodec(), 'shop.Clock', 'DartClock', DartClock.new)];" in module
    assert "  shop_app:\n    path: ../../app\n" in (tmp_path / "dart/out/dart/pubspec.yaml").read_text(encoding="utf-8")


def test_javascript_and_dart_implementations_need_their_library(tmp_path):
    source = '@javascript.implementation("JsClock")\n@dart.implementation("DartClock")\ninterface Clock { now(): int64; }\n'
    compiler = web_module(tmp_path / "missing", source, "  wasm: {}\n  dart: {}\n")

    for target, message in (("wasm", "Clock names a JavaScript implementation, so set targets.wasm.implementations"), ("dart", "Clock names a Dart implementation, so set targets.dart.implementations")):
        with pytest.raises(SemanticError, match=message) as raised:
            compiler.generate(target, tmp_path / f"missing/{target}")

        assert raised.value.code == "IMPLEMENTATION_LIBRARY"

    shared = web_module(tmp_path / "shared", source, "  wasm: {implementations: ./services.mjs}\n  dart: {implementations: app/lib/services.dart, web: true}\n")

    for target in ("wasm", "dart"):
        with pytest.raises(SemanticError, match="Clock names implementations in Dart and JavaScript, which share one web binary because targets.dart.web is true") as raised:
            shared.generate(target, tmp_path / f"shared/{target}")

        assert raised.value.code == "IMPLEMENTATION_CONFLICT"


@pytest.mark.parametrize(
    ("library", "pubspec", "message"),
    [
        ("app/lib/services.txt", "name: shop_app\n", "must name an existing Dart library inside the lib folder of a package"),
        ("app/services.dart", "name: shop_app\n", "must name an existing Dart library inside the lib folder of a package"),
        ("app/lib/absent.dart", "name: shop_app\n", "must name an existing Dart library inside the lib folder of a package"),
        ("app/lib/services.dart", "description: no name\n", "must name a library of a package whose pubspec.yaml has a name"),
        ("app/lib/services.dart", "name: class\n", "whose pubspec.yaml has a name"),
        ("app/lib/services.dart", b"name: shop_app\ndescription: \xff\n", "whose pubspec.yaml is readable UTF-8"),
    ],
)
def test_the_dart_implementations_library_must_belong_to_a_package(tmp_path, library, pubspec, message):
    for path in ("app/lib/services.dart", "app/lib/services.txt", "app/services.dart"):
        (tmp_path / path).parent.mkdir(parents=True, exist_ok=True)
        (tmp_path / path).write_text("", encoding="utf-8")

    (tmp_path / "app/pubspec.yaml").write_bytes(pubspec if isinstance(pubspec, bytes) else pubspec.encode())
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets:\n  dart: {{implementations: {library}}}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text("interface Clock { now(): int64; }\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=message) as raised:
        Compiler.from_file(tmp_path / "module.yaml").generate("dart", tmp_path / "out")

    assert raised.value.code == "CONFIG_VALUE"


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ('@kotlin.implementation("app.Clock")\ninterface Clock +cpp { static count(): int32; }', "ANNOTATION_PLACEMENT", "no instance operations"),
        ('@kotlin.implementation("app.Clock")\ncallback Done(): void;', "ANNOTATION_PLACEMENT", "@kotlin.implementation is not allowed on a callback"),
        ('@kotlin.implementation("app..Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "expects a class name such as com.example.app.TokenStore, not app..Clock"),
        ('@java.implementation("app.class.Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not app.class.Clock"),
        ('@java.implementation("app.record")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not app.record"),
        ('@kotlin.implementation("app.object.Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not app.object.Clock"),
        ('@csharp.implementation("App.class")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not App.class"),
        ('@swift.implementation("class")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not class"),
        ('@python.implementation("Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "a module path and class"),
        ('@kotlin.implementation("app.Clock")\ninterface Clock +cpp { now(): int64; }', "IMPLEMENTATION_LANGUAGE", "Clock is marked \\+cpp, so Kotlin cannot implement it. Add \\+kotlin or remove @kotlin.implementation"),
        ('@swift.implementation("Clock")\n@objc.implementation("APPClock")\ninterface Clock { now(): int64; }', "IMPLEMENTATION_CONFLICT", "Clock names implementations in Swift and Objective-C"),
        (SOURCE, "IMPLEMENTATION_CONFLICT", "Clock names implementations in Kotlin and Java"),
    ],
)
def test_named_implementations_are_validated_against_their_language_and_interface(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        generate(tmp_path, source, "cpp")

    assert raised.value.code == code


@pytest.mark.parametrize(("target", "name"), [("java", "app.record.Clock"), ("kotlin", "app.native.Clock")])
def test_a_package_may_use_a_word_its_language_accepts_there(tmp_path, target, name):
    output = generate(tmp_path, f'@{target}.implementation("{name}")\ninterface Clock {{ now(): int64; }}', target)

    assert f"{name}()" in text(output, "/Clock.java" if target == "java" else "/Clock.kt")


@pytest.mark.parametrize("source", ["@swift.main_actor\ninterface Bar { title(): string; }", '@swift.implementation("AppBar")\ninterface Bar { @swift.main_actor title(): string; }'])
def test_the_main_actor_is_rejected_where_no_named_class_is_created(tmp_path, source):
    with pytest.raises(SemanticError, match="@swift.main_actor is not implemented here for the swift target") as raised:
        generate(tmp_path, source, "swift")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


def test_an_interface_that_adds_only_static_operations_to_its_base_can_name_an_implementation(tmp_path):
    source = 'interface Clock { now(): int64; }\n@kotlin.implementation("app.WallClock")\ninterface WallClock : Clock +kotlin +cpp { static zones(): int32; }\n'

    assert "fun create(): WallClock = app.WallClock()" in text(generate(tmp_path, source, "kotlin"), "/WallClock.kt")


@pytest.mark.parametrize("name", ["'shop_app'", '"shop_app"  # The app.', "shop_app # The app."])
def test_the_package_name_of_the_dart_implementations_may_be_quoted_or_commented(tmp_path, name):
    (tmp_path / "app/lib").mkdir(parents=True)
    (tmp_path / "app/lib/services.dart").write_text("", encoding="utf-8")
    (tmp_path / "app/pubspec.yaml").write_text(f"name: {name}\n", encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: shop}\nsources: [shop.idl]\ntargets: {dart: {implementations: app/lib/services.dart}}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text("interface Clock { now(): int64; }\n", encoding="utf-8")

    _, manifests, _ = load_source_config(config)

    assert manifests[("shop",)].dart_implementations.library == "package:shop_app/services.dart"
