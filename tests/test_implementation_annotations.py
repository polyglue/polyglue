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
    return next(path for path in output.rglob(f"*{suffix}")).read_text(encoding="utf-8")


def test_kotlin_and_java_bindings_create_the_named_class_and_declare_it_in_the_jni_glue(tmp_path):
    source = SOURCE.replace('@java.implementation("app.JavaLedger")\n', "")
    kotlin = generate(tmp_path / "kotlin", source, "kotlin")
    binding = text(kotlin, "ClockBinding.kt")
    glue = text(kotlin, "shop-kotlin.cpp")
    assert "    @JvmStatic\n    fun createImplementation() {\n        val implementation = app.KotlinClock()\n        set(implementation, implementation)\n" in binding
    assert 'const polyglue::jni::Creators::Declaration shopClockCreator{shop_clock_service_key(), ::polyglue::abi::serviceLanguageKotlin, "app.KotlinClock", "app/shop/kotlin/ClockBinding"};' in glue

    source = SOURCE.replace('@kotlin.implementation("app.KotlinClock")\n', "").replace("    async later(by: int64): int64;\n", "")
    java = generate(tmp_path / "java", source, "java")
    assert "    static void createImplementation() {\n        new ClockBinding().set(new app.JavaLedger());\n" in text(java, "ClockBinding.java")
    assert '::polyglue::abi::serviceLanguageJava, "app.JavaLedger", "app/shop/ClockBinding"};' in text(java, "shop-java.cpp")

    plain = generate(tmp_path / "plain", source.replace('@java.implementation("app.JavaLedger")\n', ""), "java")
    assert "createImplementation" not in text(plain, "ClockBinding.java") and "Creators::Declaration" not in text(plain, "shop-java.cpp")


def test_swift_and_objc_bindings_create_the_named_class_on_first_use(tmp_path):
    swift = generate(tmp_path / "swift", '@swift.implementation("ShopClock")\ninterface Clock { now(): int64; }\n', "swift")
    creator = text(swift, "shop-implementations.swift")
    assert "@c(shop_clock_create_swift)\npublic func shopClockCreateSwift(_ details: Swift.UnsafeMutablePointer<Swift.OpaquePointer?>?) -> polyglue_status {\n    ServiceRegistry.create((any Clock).self, details: details) { ShopClock() }\n}" in creator
    assert "polyglue_service_declare_function(shop_clock_service_key(), POLYGLUE_SERVICE_LANGUAGE_SWIFT," in text(swift, "shop-implementations.c")
    assert '"ShopImplementations"' in text(swift, "Package.swift") and "public static func create(_ type: (any Clock).Type" in text(swift, "shop.swift")

    plain = generate(tmp_path / "plain", "interface Clock { now(): int64; }\n", "swift")
    assert not (plain / "implementations").exists() and "Implementations" not in text(plain, "Package.swift")

    bar = generate(tmp_path / "bar", '@swift.implementation("AppBar")\n@swift.main_actor\ninterface Bar { title(): string; }\n', "swift")
    assert "_ make: @MainActor () throws -> any Bar & Swift.Sendable) -> polyglue_status {" in text(bar, "shop.swift") and "try set(type, MainActor.assumeIsolated(make))" in text(bar, "shop.swift")
    assert "shop_bar_create_swift, shop_on_main_thread, NULL);" in text(bar, "shop-implementations.c")
    assert "assumeIsolated" not in text(swift, "shop.swift") and "shop_clock_create_swift, NULL, NULL);" in text(swift, "shop-implementations.c") and "main_thread" not in text(swift, "shop-implementations.c")

    objc = generate(tmp_path / "objc", '@objc.implementation("APPClock")\ninterface Clock { now(): int64; }\n', "objc")
    glue = text(objc, "shop-clock.mm")
    assert 'ObjcCreators::declare(shop_clock_service_key(), "APPClock", create);' in glue and "const ShopClockCreator declaredShopClock;" in glue


def test_csharp_and_python_bindings_create_the_named_class_on_first_use(tmp_path):
    csharp = generate(tmp_path / "csharp", '@csharp.implementation("App.ShopClock")\ninterface Clock { now(): int64; }\n', "csharp")
    services = text(csharp, "PolyGlueServices.cs")
    assert "#pragma warning disable CA2255" in services and "[global::System.Runtime.CompilerServices.ModuleInitializer]" in services
    assert 'PolyGlueCreators.Declare("shop.Clock", "App.ShopClock", static () => ServiceRegistry.Set<global::Shop.Clock>(new global::App.ShopClock()));' in services and "PolyGlueSlot<global::Shop.Clock>.Service = ClockService.Instance;" in services
    assert 'const polyglue::csharp::Declaration shopClockCreator{shop_clock_service_key(), "App.ShopClock"};' in text(csharp, "shop-csharp.cpp")

    plain = generate(tmp_path / "plain", "interface Clock { now(): int64; }\n", "csharp")
    assert "PolyGlueCreators" not in text(plain, "PolyGlueServices.cs") and "Declaration" not in text(plain, "shop-csharp.cpp")

    python = generate(tmp_path / "python", '@python.implementation("app.services.ShopClock")\ninterface Clock { now(): int64; }\n', "python")
    glue = text(python, "shop-python.cpp")
    assert 'return polyglue::python::Creators::create("shop.Clock", "app.services.ShopClock", "shop.bindings", "Clock", false, details);' in glue
    assert 'polyglue::python::Creators::declare(shop_clock_service_key(), "app.services.ShopClock", Creation::createShopClock);' in glue and "const bool Creation::declared = Creation::declare();" in glue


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
    assert 'import * as polyglueImplementations from "./shop-services.mjs";' in module
    assert 'declareCreator("shop.Clock", () => ServiceRegistry.set(Clock, new (implementationClass(polyglueImplementations, "./shop-services.mjs", "JsClock", "shop.Clock"))()));' in module
    assert 'const polyglue::wasm::Creation::Declaration shopClockCreator{shop_clock_service_key(), ::polyglue::abi::serviceLanguageJavascript, "JsClock"};' in text(tmp_path / "javascript/wasm", "shop-wasm.cpp")

    source = '@dart.implementation("DartClock")\ninterface Clock { now(): int64; async later(by: int64): int64; }\n'
    dart = web_module(tmp_path / "dart", source, "  dart: {implementations: app/lib/services.dart}\n")
    dart.generate("dart", tmp_path / "dart/out")
    registry = (tmp_path / "dart/out/dart/lib/src/service_registry.dart").read_text(encoding="utf-8")
    assert "import 'package:shop_app/services.dart' as polyglue_implementations;" in registry
    assert "    bridge.offerService<Clock>('polyglue_dart_service_offer_shop_clock', 'shop.Clock', 'DartClock', polyglue_implementations.DartClock.new, dispatchClock, startClock);" in registry
    assert "  shop_app:\n    path: ../../app\n" in (tmp_path / "dart/out/dart/pubspec.yaml").read_text(encoding="utf-8")
    glue = text(tmp_path / "dart/out", "shop-dart.cpp")
    assert 'const polyglue::dart::Creators::Declaration shopClockCreator{shop_clock_service_key(), "DartClock"};' in glue and "polyglue::dart::Creators::offer(attachment, key," in glue

    # Dart Web runs on the WebAssembly instance, so the web glue declares the Dart class and the web module declares how Dart creates it.
    web = web_module(tmp_path / "web", source.replace(" async later(by: int64): int64;", ""), "  dart: {implementations: app/lib/services.dart, web: true}\n  wasm: {}\n")
    web.generate("dart", tmp_path / "web/dart")
    registry = (tmp_path / "web/dart/dart/lib/src/web/service_registry.dart").read_text(encoding="utf-8")
    assert "        bridge.declareCreator('shop.Clock', () => ServiceRegistry.set<Clock>(representationValue(polyglue_implementations.DartClock())));" in registry
    web.generate("wasm", tmp_path / "web/wasm")
    assert '::polyglue::abi::serviceLanguageDart, "DartClock"};' in text(tmp_path / "web/wasm", "shop-wasm.cpp")


def test_the_javascript_bundle_hosts_interfaces_only_dart_web_implements(tmp_path):
    source = "interface Lamp +dart { glow(): int32; }\n"
    web = web_module(tmp_path / "web", source, "  dart: {web: true}\n  wasm: {}\n")
    web.generate("wasm", tmp_path / "web/wasm")
    alone = web_module(tmp_path / "alone", source, "  wasm: {}\n")
    alone.generate("wasm", tmp_path / "alone/wasm")

    # Dart Web implements the lamp through the bundle, while TypeScript still offers it only for calls.
    assert "function polyglueDispatchLamp(" in text(tmp_path / "web/wasm", "shop.mjs") and "ImplementableServiceType<Lamp>" not in text(tmp_path / "web/wasm", "shop.d.mts")
    assert "function polyglueDispatchLamp(" not in text(tmp_path / "alone/wasm", "shop.mjs")


def test_javascript_and_dart_implementations_need_their_library(tmp_path):
    source = '@javascript.implementation("JsClock")\n@dart.implementation("DartClock")\ninterface Clock { now(): int64; }\n'
    compiler = web_module(tmp_path / "missing", source, "  wasm: {}\n  dart: {}\n")

    for target, message in (("wasm", "Clock name a JavaScript implementation, so set targets.wasm.implementations"), ("dart", "Clock name a Dart implementation, so set targets.dart.implementations")):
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
        ('@kotlin.implementation("app.Clock")\ninterface Clock +cpp { static count(): int32; }', "ANNOTATION_PLACEMENT", "only static operations"),
        ('@kotlin.implementation("app.Clock")\ncallback Done(): void;', "ANNOTATION_PLACEMENT", "@kotlin.implementation is not allowed on a callback"),
        ('@kotlin.implementation("app..Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "expects a class name such as com.example.app.TokenStore, not app..Clock"),
        ('@java.implementation("app.class.Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not app.class.Clock"),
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


@pytest.mark.parametrize("source", ["@swift.main_actor\ninterface Bar { title(): string; }", '@swift.implementation("AppBar")\ninterface Bar { @swift.main_actor title(): string; }'])
def test_the_main_actor_is_rejected_where_no_named_class_is_created(tmp_path, source):
    with pytest.raises(SemanticError, match="@swift.main_actor is not implemented here for the swift target") as raised:
        generate(tmp_path, source, "swift")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


def test_an_interface_that_adds_only_static_operations_to_its_base_can_name_an_implementation(tmp_path):
    source = 'interface Clock { now(): int64; }\n@kotlin.implementation("app.WallClock")\ninterface WallClock : Clock +kotlin +cpp { static zones(): int32; }\n'

    assert "val implementation = app.WallClock()" in text(generate(tmp_path, source, "kotlin"), "WallClockBinding.kt")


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
