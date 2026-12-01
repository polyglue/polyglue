from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.native_type import NativeType
from polyglue.semantic_error import SemanticError
from polyglue.swift_profile import swift_type

GREETINGS = """
record Greeting { text: string; count: int32; }

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    static version(): int32;
    greet(name: string): Greeting;
    announce(listener: Listener, name: string): int32;
}

interface Listener +cpp +kotlin +swift {
    onGreeting(greeting: Greeting): void;
}

interface Store {
    count(): int32;
}
"""


def compiler(root: Path, source: str = GREETINGS) -> Compiler:
    config = root / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  kotlin: {package: app.greetings}\n", encoding="utf-8")
    (root / "greetings.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_cpp_declares_static_operations_and_keeps_other_languages_call_only(tmp_path):
    files = compiler(tmp_path).generate("cpp", tmp_path / "cpp")
    header = (tmp_path / "cpp/polyglue-native.h").read_text(encoding="utf-8")
    bindings = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")
    source = (tmp_path / "cpp/polyglue-native.cpp").read_text(encoding="utf-8")

    assert "polyglue-native.cpp" in files
    assert "static ::std::shared_ptr<Greeter> create(::std::string prefix);" in bindings
    assert "static int32_t version();" in bindings
    assert "polyglue_status POLYGLUE_CALL polyglue_greetings_statics_greeter_provider(polyglue_token *owner);" in header
    assert "static inline polyglue_status polyglue_greetings_static_greeter_create(polyglue_bytes_view arg1, polyglue_token *result) {" in header
    assert "static inline polyglue_status polyglue_greetings_static_greeter_version(int32_t *result) {" in header
    assert "auto value = ::app::Greeter::create(" in source
    assert 'extern "C" polyglue_status POLYGLUE_CALL polyglue_greetings_statics_greeter_provider(polyglue_token* owner) {' in source
    assert "GreeterStatics" not in bindings
    assert "friend class detail::ListenerProxy;" not in bindings
    assert "friend class detail::GreeterProxy;" not in bindings


def test_cpp_proxy_is_the_only_derivation_of_an_interface_cpp_does_not_implement(tmp_path):
    source = "interface Parent +kotlin { ping(): void; } interface Child : Parent +kotlin { pong(): void; } interface Store { count(): int32; }"
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: family}\nsources: [family.idl]\n", encoding="utf-8")
    (tmp_path / "family.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "cpp")
    bindings = (tmp_path / "cpp/polyglue-native.hpp").read_text(encoding="utf-8")

    assert "friend class detail::ParentProxy;" in bindings
    assert "    friend class Child;" in bindings
    assert "Parent() = default;" in bindings
    assert not (tmp_path / "cpp/polyglue-native.cpp").exists()


def test_kotlin_calls_static_operations_and_implements_only_its_marked_interfaces(tmp_path):
    compiler(tmp_path).generate("kotlin", tmp_path / "kotlin")
    package = tmp_path / "kotlin/kotlin/app/greetings"
    greeter = (package / "Greeter.kt").read_text(encoding="utf-8")
    greeter_binding = (package / "GreeterBinding.kt").read_text(encoding="utf-8")
    listener_binding = (package / "ListenerBinding.kt").read_text(encoding="utf-8")
    registry = (package / "GreeterRegistry.kt").read_text(encoding="utf-8")
    jni = (tmp_path / "kotlin/polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "public sealed interface Greeter : AutoCloseable {" in greeter
    assert "public fun `create`(`prefix`: kotlin.String): Greeter = GreeterBinding.`create`(`prefix`)" in greeter
    assert "nativeStatic(0, polyglueInput, polyglueInputBytes, polyglueResult, polyglueResultBytes)" in greeter_binding
    assert "return GreeterBinding.adopt(polyglueResult, 0)" in greeter_binding
    assert "ListenerBinding.lend(`listener`, polyglueLent).copyInto(polyglueInput, 0)" in greeter_binding
    assert "polyglueLent.forEach { it.close() }" in greeter_binding
    assert "nativeBind" not in greeter_binding and "ServiceRegistry.set" not in registry
    assert "throw PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidArgument)" in greeter_binding
    assert "val provider = bind(value, ServiceRegistry.context)" in listener_binding
    assert "Java_app_greetings_GreeterBinding_nativeStatic" in jni
    assert "polyglue_greetings_static_greeter_create(argument1, &nativeResult);" in jni
    assert "Java_app_greetings_GreeterBinding_nativeBind" not in jni and "Java_app_greetings_ListenerBinding_nativeBind" in jni


def test_swift_call_only_interfaces_are_final_classes_with_static_operations(tmp_path):
    compiler(tmp_path).generate("swift", tmp_path / "swift")
    source = (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")

    assert "public final class Greeter {" in source
    assert "    public static func create(prefix polyglueArg1: Swift.String) throws -> Greeter {" in source
    assert "polyglue_greetings_static_greeter_create(polyglueView1, &result)" in source
    assert "return Greeter(provider: PolyGlueProvider(taking: result))" in source
    assert "public func announce(listener polyglueArg1: any Listener & Swift.Sendable, name polyglueArg2: Swift.String) throws -> Swift.Int32 {" in source
    assert "let polyglueLent1 = try polyglueLend(polyglueArg1)" in source
    assert "public static func get(_ type: Greeter.Type) throws -> Greeter {" in source
    assert "public static func set(_ type: (any Listener).Type" in source
    assert "public static func set(_ type: Greeter.Type" not in source


def test_swift_types_wrap_optional_implementable_interfaces():
    listener = NativeType(("demo", "Listener"), "polyglue_token", "Listener", owned_name="polyglue_token", interface="polyglue_demo_interface_listener", captures_providers=True)
    optional = NativeType(("optional", "listener"), "polyglue_demo_optional_listener", "", optional_payload=listener)

    assert swift_type(optional) == "(any Listener & Swift.Sendable)?"
    assert swift_type(optional, frozenset({"Listener"})) == "Listener?"


@pytest.mark.parametrize(
    ("target", "source", "message"),
    [
        ("swift", "interface Greeter +cpp +swift { static create(): Greeter; greet(): string; }", "Swift calls static operations only"),
        ("swift", "interface Greeter +cpp { greet(): string; } interface Relay +swift { forward(greeter: Greeter): void; }", "A Swift implementation of Relay"),
        ("swift", "interface Greeter +cpp { async greet(): string; }", "Swift cannot call async operations"),
        ("kotlin", "interface Greeter +cpp { greet(): string; } interface Relay +kotlin { forward(greeter: Greeter): void; }", "A Kotlin implementation of Relay"),
        ("objc", "interface Greeter +cpp { static create(): Greeter; greet(): string; }", "Static operations currently require"),
        ("objc", "interface Greeter +cpp { greet(): string; relay(): Greeter; }", "Interface references currently require"),
        ("kotlin", "interface Greeter +cpp { greet(): string; } record Badge { owner: Greeter; } interface Desk +cpp { badge(): Badge; }", "Interface references currently require"),
        ("kotlin", "interface Greeter +cpp { greet(): string; } interface Desk +cpp { async open(): Greeter; }", "Async operations with interface references"),
    ],
)
def test_unsupported_direct_calls_fail_before_writing(tmp_path, target, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate(target, tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"
    assert not (tmp_path / "out").exists()
