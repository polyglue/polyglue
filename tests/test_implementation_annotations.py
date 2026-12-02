import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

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
    config.write_text("module: {name: shop}\nsources: [shop.idl]\ntargets:\n  cpp: {}\n  kotlin: {package: app.shop}\n  java: {package: app.shop}\n  swift: {}\n  objc: {prefix: Shop}\n  dart: {package: shop}\n", encoding="utf-8")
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
    assert 'const polyglue_jni::Creators::Declaration shopClockCreator{shop_clock_service_key(), POLYGLUE_SERVICE_LANGUAGE_KOTLIN, "app.KotlinClock", "app/shop/ClockBinding"};' in glue

    source = SOURCE.replace('@kotlin.implementation("app.KotlinClock")\n', "").replace("    async later(by: int64): int64;\n", "")
    java = generate(tmp_path / "java", source, "java")
    assert "    static void createImplementation() {\n        new ClockBinding().set(new app.JavaLedger());\n" in text(java, "ClockBinding.java")
    assert 'POLYGLUE_SERVICE_LANGUAGE_JAVA, "app.JavaLedger", "app/shop/ClockBinding"};' in text(java, "shop-java.cpp")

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

    objc = generate(tmp_path / "objc", '@objc.implementation("APPClock")\ninterface Clock { now(): int64; }\n', "objc")
    glue = text(objc, "shop-clock.mm")
    assert 'ObjcCreators::declare(shop_clock_service_key(), "APPClock", create);' in glue and "const ShopClockCreator declaredShopClock;" in glue


def test_csharp_and_python_bindings_create_the_named_class_on_first_use(tmp_path):
    csharp = generate(tmp_path / "csharp", '@csharp.implementation("App.ShopClock")\ninterface Clock { now(): int64; }\n', "csharp")
    services = text(csharp, "PolyGlueServices.cs")
    assert "#pragma warning disable CA2255" in services and "[global::System.Runtime.CompilerServices.ModuleInitializer]" in services
    assert 'PolyGlueCreators.Declare("shop.Clock", "App.ShopClock", static () => ServiceRegistry.Set<global::Shop.Clock>(new global::App.ShopClock()));' in services
    assert 'const polyglue_csharp::Declaration shopClockCreator{shop_clock_service_key(), "App.ShopClock"};' in text(csharp, "shop-csharp.cpp")

    plain = generate(tmp_path / "plain", "interface Clock { now(): int64; }\n", "csharp")
    assert "ModuleInitializer" not in text(plain, "PolyGlueServices.cs") and "Declaration" not in text(plain, "shop-csharp.cpp")

    python = generate(tmp_path / "python", '@python.implementation("app.services.ShopClock")\ninterface Clock { now(): int64; }\n', "python")
    glue = text(python, "shop-python.cpp")
    assert 'return polyglue_python::Creators::create("shop.Clock", "app.services.ShopClock", "shop.bindings", "Clock", details);' in glue
    assert 'polyglue_python::Creators::declare(shop_clock_service_key(), "app.services.ShopClock", Creation::createShopClock);' in glue and "const bool Creation::declared = Creation::declare();" in glue


def test_a_target_that_cannot_create_its_named_implementation_rejects_it(tmp_path):
    with pytest.raises(SemanticError, match="Creating the implementation named by @dart.implementation is not implemented yet for the dart target") as raised:
        generate(tmp_path, '@dart.implementation("ShopClock")\ninterface Clock { now(): int64; }\n', "dart")

    assert raised.value.code == "NATIVE_UNSUPPORTED"


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ('@kotlin.implementation("app.Clock")\ninterface Clock +cpp { static count(): int32; }', "ANNOTATION_PLACEMENT", "only static operations"),
        ('@kotlin.implementation("app.Clock")\ncallback Done(): void;', "ANNOTATION_PLACEMENT", "@kotlin.implementation is not allowed on a callback"),
        ('@kotlin.implementation("app..Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "expects a class name such as com.example.app.TokenStore, not app..Clock"),
        ('@java.implementation("app.class.Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "not app.class.Clock"),
        ('@python.implementation("Clock")\ninterface Clock { now(): int64; }', "ANNOTATION_ARGUMENTS", "a module path and class"),
        ('@kotlin.implementation("app.Clock")\ninterface Clock +cpp { now(): int64; }', "IMPLEMENTATION_LANGUAGE", "Clock is marked \\+cpp, so Kotlin cannot implement it. Add \\+kotlin or remove @kotlin.implementation"),
        ('@csharp.implementation("App.Clock")\ninterface Clock { async now(): int64; }', "NATIVE_UNSUPPORTED", "C# implementations of interfaces with async operations"),
        ('@swift.implementation("Clock")\n@objc.implementation("APPClock")\ninterface Clock { now(): int64; }', "IMPLEMENTATION_CONFLICT", "Clock names implementations in Swift and Objective-C"),
        (SOURCE, "IMPLEMENTATION_CONFLICT", "Clock names implementations in Kotlin and Java"),
    ],
)
def test_named_implementations_are_validated_against_their_language_and_interface(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        generate(tmp_path, source, "cpp")

    assert raised.value.code == code
