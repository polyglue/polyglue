from pathlib import Path

from polyglue.compiler import Compiler

SOURCE = """
record Greeting { text: string; count: int32; }

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    static note(text: string): void;
    greet(name: string): Greeting;
    announce(listener: Listener, name: string): int32;
}

interface Listener +cpp +kotlin +objc +swift +dart +js {
    onGreeting(greeting: Greeting): void;
}
"""


def generate(root: Path, target: str) -> Path:
    config = root / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  kotlin: {package: app.greetings}\n", encoding="utf-8")
    (root / "greetings.idl").write_text(SOURCE, encoding="utf-8")
    output = root / target
    Compiler.from_file(config).generate(target, output)
    return output


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def test_every_c_call_and_provider_entry_carries_optional_details_named_by_idl_identity(tmp_path):
    header = text(generate(tmp_path, "c") / "polyglue-native.h")

    assert "#include <polyglue/error-details.h>" in header
    assert "polyglue_status (POLYGLUE_CALL *onGreeting)(void *cookie, polyglue_greetings_value_greeting arg1, polyglue_error_details **details);" in header
    assert "polyglue_greetings_call_greeter_greet(polyglue_token owner, polyglue_bytes_view arg1, polyglue_owned_polyglue_greetings_value_greeting *result, polyglue_error_details **details) {" in header
    assert 'polyglue_error_details_publish(details, status, polyglue_error_text("greetings.Greeter.greet"), polyglue_error_text("call"), polyglue_error_text(polyglue_status_name(status)));' in header
    assert "if (status == POLYGLUE_OK && details && *details) {" in header
    assert 'polyglue_error_text("greetings.GreeterStatics.create"), polyglue_error_text("provider lookup")' in header
    assert "polyglue_greetings_static_greeter_note(polyglue_bytes_view arg1, polyglue_error_details **details) {" in header


def test_cpp_publishes_provider_failures_and_raises_the_details_it_receives(tmp_path):
    bindings = text(generate(tmp_path, "cpp") / "polyglue-native.hpp")

    assert 'return ::polyglue::detail::ErrorDetailsAbi::fail(details, "greetings.Greeter.greet", ::std::current_exception());' in bindings
    assert "throw ::polyglue::RuntimeError(::polyglue::StatusCode::from(polyglueStatus), ::polyglue::detail::ErrorDetailsAbi::adopt(polyglueDetails));" in bindings


def test_managed_targets_carry_details_in_both_directions(tmp_path):
    kotlin = generate(tmp_path, "kotlin")
    jni = text(kotlin / "polyglue-kotlin.cpp")
    binding = "\n".join(text(path) for path in (kotlin / "kotlin").rglob("*Binding.kt"))
    assert "polyglue_jni::Errors::raise(env, status, details);" in jni
    assert 'send, receive, nullptr, nullptr, details, "greetings.Listener.onGreeting");' in jni
    assert "error.record(failure)" in binding and "polyglue.support.PolyGlueRuntimeError.record(failure, error)" in binding

    swift = text(generate(tmp_path, "swift") / "polyglue-native.swift")
    assert "try PolyGlueSupport.Provider.check(status, details: polyglueDetails)" in swift
    assert 'return PolyGlueSupport.ErrorDetails.fail(details, operation: "greetings.Listener.onGreeting", error: error)' in swift
    assert "public typealias PolyGlueErrorDetails = PolyGlue.PolyGlueErrorDetails" in swift

    objc = "\n".join(text(path) for path in (generate(tmp_path, "objc") / "objc").glob("*.mm"))
    assert "polyglue::ObjcBridge::check(invoked, details, error)" in objc
    assert 'polyglue::ObjcBridge::providerFailure(error, details, "greetings.Listener.onGreeting")' in objc

    dart = text(generate(tmp_path, "dart") / "polyglue-dart.cpp")
    assert "polyglue::detail::ByteValues* outputValues, polyglue_error_details** details) {" in dart
    assert 'details, "greetings.Listener.onGreeting");' in dart

    wasm = generate(tmp_path, "wasm")
    assert 'details, "greetings.Listener.onGreeting");' in text(wasm / "polyglue-wasm.cpp")
    assert "readonly details: PolyGlueErrorDetails | null;" in text(wasm / "polyglue-wasm.d.mts")
