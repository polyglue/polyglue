from pathlib import Path

import pytest
from native_headers import read_header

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

interface Listener +cpp +kotlin +objc +swift {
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
    header = read_header(tmp_path / "cpp/greetings.h")
    bindings = read_header(tmp_path / "cpp/greetings.hpp")
    source = (tmp_path / "cpp/greetings.cpp").read_text(encoding="utf-8")

    assert "greetings.cpp" in files
    assert "static ::std::shared_ptr<Greeter> create(::std::string prefix);" in bindings
    assert "static int32_t version();" in bindings
    assert "polyglue_status POLYGLUE_CALL greetings_greeter_statics_provider(polyglue_token *owner);" in header
    assert "static inline polyglue_status greetings_greeter_create(polyglue_bytes_view prefix, polyglue_token *result, polyglue_error_details **details) {" in header
    assert "static inline polyglue_status greetings_greeter_version(int32_t *result, polyglue_error_details **details) {" in header
    assert "auto value = ::app::Greeter::create(" in source
    assert 'extern "C" polyglue_status POLYGLUE_CALL greetings_greeter_statics_provider(polyglue_token* owner) {' in source
    assert "GreeterStatics" not in bindings
    assert "friend class detail::ListenerProxy;" not in bindings
    assert "friend class detail::GreeterProxy;" not in bindings


def test_cpp_proxy_is_the_only_derivation_of_an_interface_cpp_does_not_implement(tmp_path):
    source = "interface Parent +kotlin { ping(): void; } interface Child : Parent +kotlin { pong(): void; } interface Store { count(): int32; }"
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: family}\nsources: [family.idl]\n", encoding="utf-8")
    (tmp_path / "family.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("cpp", tmp_path / "cpp")
    bindings = read_header(tmp_path / "cpp/family.hpp")

    assert "friend class detail::ParentProxy;" in bindings
    assert "    friend class Child;" in bindings
    assert "Parent() = default;" in bindings
    assert not (tmp_path / "cpp/family.cpp").exists()


def test_kotlin_calls_static_operations_and_implements_only_its_marked_interfaces(tmp_path):
    compiler(tmp_path).generate("kotlin", tmp_path / "kotlin")
    package = tmp_path / "kotlin/kotlin/app/greetings"
    greeter = (package / "Greeter.kt").read_text(encoding="utf-8")
    greeter_binding = (package / "GreeterBinding.kt").read_text(encoding="utf-8")
    listener_binding = (package / "ListenerBinding.kt").read_text(encoding="utf-8")
    registry = (package / "GreeterRegistry.kt").read_text(encoding="utf-8")
    jni = (tmp_path / "kotlin/greetings-kotlin.cpp").read_text(encoding="utf-8")

    # A call-only interface stays open, because a module that imports this one may derive from it.
    assert "Kotlin calls it and cannot implement it: passing a Kotlin object for it fails with InvalidArgument. */" in greeter and "public interface Greeter {" in greeter
    assert "public fun `create`(`prefix`: kotlin.String): Greeter = GreeterBinding.`create`(`prefix`)" in greeter
    assert "nativeStatic(0, polyglueInput, polyglueInputBytes, polyglueResult, polyglueResultBytes)" in greeter_binding
    assert "return GreeterBinding.read(polyglueResult, 0, polyglueExchange)" in greeter_binding
    assert "ListenerBinding.write(`listener`, polyglueExchange).copyInto(polyglueInput, 0)" in greeter_binding
    assert "val polyglueExchange = polyglue.support.PolyGlueExchange.caller()" in greeter_binding
    assert "nativeBind" not in greeter_binding and "ServiceRegistry.set" not in registry
    assert "throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidArgument)" in greeter_binding
    assert "val provider = provide(value, polyglue.support.kotlin.ServiceRegistry.host)" in listener_binding
    assert "Java_app_greetings_GreeterBinding_nativeStatic" in jni
    assert "greetings_greeter_create(argument1, &nativeResult, &details);" in jni
    assert "Java_app_greetings_GreeterBinding_nativeBind" not in jni and "Java_app_greetings_ListenerBinding_nativeBind" in jni


def test_swift_call_only_interfaces_are_open_classes_with_static_operations(tmp_path):
    compiler(tmp_path).generate("swift", tmp_path / "swift")
    source = (tmp_path / "swift/greetings.swift").read_text(encoding="utf-8")

    assert "open class Greeter: PolyGlueSupport.ProviderBacked, @unchecked Swift.Sendable {" in source
    assert "    public static func create(prefix: Swift.String) throws -> Greeter {" in source
    assert "greetings_greeter_create(polyglueView1, &result, &polyglueDetails)" in source
    assert "return try Greeter(provider: PolyGlueSupport.Provider(holding: result))" in source
    assert "public func announce(listener: any Listener & Swift.Sendable, name: Swift.String) throws -> Swift.Int32 {" in source
    assert "let polyglueLent1 = try polyglueLend(polyglueArg1)" in source
    assert "public static func get(_ type: Greeter.Type) throws -> Greeter {" in source
    assert "public static func set(_ type: (any Listener).Type" in source
    assert "public static func set(_ type: Greeter.Type" not in source


def test_objc_call_only_interfaces_are_classes_with_static_operations(tmp_path):
    compiler(tmp_path).generate("objc", tmp_path / "objc")
    objc = tmp_path / "objc/objc"
    greeter = (objc / "greetings-greeter.h").read_text(encoding="utf-8")
    greeter_source = (objc / "greetings-greeter.mm").read_text(encoding="utf-8")
    listener = (objc / "greetings-listener.h").read_text(encoding="utf-8")
    listener_source = (objc / "greetings-listener.mm").read_text(encoding="utf-8")
    private = (objc / "interfaces-private.h").read_text(encoding="utf-8")

    assert "@interface GreetingsGreeter : NSObject" in greeter and "@protocol GreetingsGreeter " not in greeter
    assert "+ (nullable GreetingsGreeter *)create:(NSString *)prefix error:(NSError * _Nullable * _Nullable)error NS_SWIFT_NAME(create(_:));" in greeter
    assert "- (BOOL)announce:(id<GreetingsListener>)listener name:(NSString *)name result:(int32_t *)result" in greeter
    assert "+ (BOOL)set:" not in greeter and "+ (nullable GreetingsGreeter *)getWithError:" in greeter
    assert "const auto invoked = greetings_greeter_create(capture.capture(arg1), &result, &details);" in greeter_source
    assert "ObjcInterface<greetings_greeter_table>::adopt(result)" in greeter_source
    assert "PolyGlueObjcProvider *lent1 __attribute__((objc_precise_lifetime)) = polyglue::ObjcInterface<greetings_listener_table>::lend(arg1, error);" in greeter_source
    assert "greetings_greeter_announce(owner, lentOwner1, capture.capture(arg2), result, &details)" in greeter_source
    assert "ObjcTable<greetings_greeter_table>" not in greeter_source
    assert "@protocol GreetingsListener <NSObject>" in listener and "+ (BOOL)set:(id<GreetingsListener>)implementation" in listener
    assert "greetings_listener_bind(context, &polyglue::ObjcTable<greetings_listener_table>::table" in listener_source
    assert "@interface GreetingsGreeter ()" in private and "@interface GreetingsListener ()" not in private
    assert "static id<GreetingsListener> _Nullable adopt(::polyglue::abi::Token owner);" in (objc / "records-private.h").read_text(encoding="utf-8")
    assert 'exclude header "interfaces-private.h"' in (objc / "module.modulemap").read_text(encoding="utf-8")


def test_swift_types_wrap_optional_implementable_interfaces():
    listener = NativeType(("demo", "Listener"), "polyglue_token", "Listener", owned_name="polyglue_token", interface="demo_listener", captures_providers=True)
    optional = NativeType(("optional", "listener"), "demo_optional_listener", "", optional_payload=listener)

    assert swift_type(optional) == "(any Listener & Swift.Sendable)?"
    assert swift_type(optional, frozenset({"Listener"})) == "Listener?"


@pytest.mark.parametrize(("target", "source", "message"), [("objc", "interface Greeter +cpp +objc { static create(): Greeter; greet(): string; }", "Objective-C calls static operations only")])
def test_unsupported_direct_calls_fail_before_writing(tmp_path, target, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate(target, tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"
    assert not (tmp_path / "out").exists()


WASM_GREETINGS = """
record Greeting { text: string; count: int32; }

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    greet(name: string): Greeting;
    announce(listener: Listener, name: string): int32;
}

interface Listener +cpp +js {
    onGreeting(greeting: Greeting): void;
}
"""


def test_wasm_calls_static_operations_and_lends_javascript_listeners(tmp_path):
    compiler(tmp_path, WASM_GREETINGS).generate("wasm", tmp_path / "wasm")
    script = (tmp_path / "wasm/greetings.mjs").read_text(encoding="utf-8")
    types = (tmp_path / "wasm/greetings.d.mts").read_text(encoding="utf-8")
    glue = (tmp_path / "wasm/greetings-wasm.cpp").read_text(encoding="utf-8")

    assert 'return bridge.callStatic("_polyglue_wasm_static_greetings_greeter_create", 1, 4, true, false, (input, inputValues) => {' in script
    assert "}, (output, outputValues) => polyglueReadGreeter(polyglueExchange, output, 0));" in script
    assert "input.set(polyglueWriteListener(polyglueExchange, polyglueArg1), 0);" in script
    assert "const provider = polyglueBindListener(bridge, value);" in script and 'bridge.lend("_polyglue_wasm_lend_greetings_listener", polyglueDispatchListener(bridge, value))' in script
    assert 'throw new globalThis.TypeError("Expected a Greeter returned by a PolyGlue call, because it is implemented in another language");' in script
    assert "function polyglueDispatchGreeter" not in script
    assert 'suffix: "greetings_greeter", dispatch: null' in script
    assert '        throw new globalThis.TypeError("Greeter is implemented in another language: receive it from a PolyGlue call");\n    }\n\n    static create(polyglueArg1) {\n        const bridge = polyglueModuleBridge();' in script
    assert "export declare abstract class Greeter {\n    static readonly [serviceBrand]?: Greeter;\n    private constructor();\n    static create(" in types
    assert "export declare abstract class Listener {\n    static readonly [serviceBrand]?: Listener;\n    static readonly [implementableBrand]: true;\n    static weaken(value: Listener): PolyGlueWeakRef<Listener>;\n}" in types
    assert "    static create(prefix: string): Greeter & { release(): void };" in types
    assert "        release: () => retained.release()," in script
    assert "    release(): void;" in types
    assert "    announce(listener: Listener, name: string): number;" in types
    assert "polyglue_wasm_static_greetings_greeter_create(std::uint32_t arguments, std::uint32_t result, std::uint32_t inputHandle, std::uint32_t outputHandle, polyglue_error_details** details) {" in glue
    assert "const auto status = greetings_greeter_create(argument1, &value, details);" in glue
    assert "polyglue::wasm::Services::lend(key, WordBridge::greetings_listener_wasm_table, greetings_listener_bind, output);" in glue
    assert "polyglue_wasm_service_set_greetings_greeter" not in glue and "greetings_greeter_wasm_table" not in glue


def test_wasm_void_listeners_may_return_a_value_but_not_a_promise(tmp_path):
    compiler(tmp_path, WASM_GREETINGS).generate("wasm", tmp_path / "wasm")
    script = (tmp_path / "wasm/greetings.mjs").read_text(encoding="utf-8")
    dispatcher = script[script.index("function polyglueDispatchListener") :]
    dispatcher = dispatcher[: dispatcher.index("\n}\n")]

    assert 'if (typeof value?.then === "function") {' in dispatcher
    assert 'throw new globalThis.TypeError("A synchronous operation must not return a Promise");' in dispatcher
    assert "value !== undefined" not in dispatcher


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("interface Greeter +cpp { static name(): string; greet(): string; }", "WASM_NAME_COLLISION", "JavaScript static name: name"),
        ("interface Greeter +cpp { static prototype(): string; greet(): string; }", "WASM_NAME_COLLISION", "JavaScript static name: prototype"),
        ("interface Greeter +cpp { static make(): Greeter; constructor(): string; }", "WASM_NAME_COLLISION", "JavaScript method name: constructor"),
        ("interface Greeter +cpp { async fetch(): string; startFetch(): string; }", "WASM_NAME_COLLISION", "cancellable start name: startFetch"),
        ("interface Greeter +cpp { static async ping(): int32; static startPing(): int32; }", "WASM_NAME_COLLISION", "cancellable start name: startPing"),
    ],
)
def test_wasm_rejects_unsupported_direct_calls_before_writing(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate("wasm", tmp_path / "out")

    assert raised.value.code == code
    assert not (tmp_path / "out").exists()


RELAY = """
interface Greeter +cpp { static create(): Greeter; greet(name: string): string; relay(relay: Relay): string; }
interface Relay +cpp +kotlin +objc +swift +dart +js { forward(greeter: Greeter): Greeter; }
"""


@pytest.mark.parametrize(
    ("target", "path", "expected"),
    [
        ("kotlin", "kotlin/app/greetings/RelayBinding.kt", ("provider.`forward`(GreeterBinding.read(input, 0, polyglueProvided))", "GreeterBinding.write(value, polyglueProvided).copyInto(output, 0)")),
        ("kotlin", "greetings-kotlin.cpp", ("const auto released = static_cast<::polyglue::Status>(polyglue_provider_release(value, nullptr));",)),
        ("swift", "greetings.swift", ("greeter: try Greeter(provider: PolyGlueSupport.Provider(retaining: arg1))", "let lent = try polyglueLend(value)", "return submit(resultCookie, lent.borrow())")),
        ("objc", "objc/greetings-relay.mm", ("polyglue::ObjcInterface<greetings_greeter_table>::retain(arg1)", "return submit(resultCookie, owner);")),
        ("dart", "dart/lib/src/greetings_relay_adapter.dart", ("provider.forward(polyglueReadGreeter(polyglueExchange, input, 0))", "polyglueWriteGreeter(polyglueExchange, value, output, 0);")),
        ("dart", "greetings-dart.cpp", ("const auto released = polyglue_provider_release(value, nullptr);",)),
        ("wasm", "greetings.mjs", ("provider.forward(polyglueReadGreeter(polyglueExchange, input, 0))", "output.set(polyglueWriteGreeter(polyglueExchange, value), 0);")),
    ],
)
def test_managed_implementations_receive_and_return_interface_references(tmp_path, target, path, expected):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  kotlin: {package: app.greetings}\n  swift: {}\n  objc: {}\n  dart: {package: app_greetings}\n  wasm: {}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text(RELAY, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    source = (tmp_path / "out" / path).read_text(encoding="utf-8")

    for line in expected:
        assert line in source


NESTED = """
interface Listener +cpp +kotlin +objc +swift { heard(count: int32): void; }

record Subscription { listener: Listener; topic: string; }

interface Hub +cpp {
    subscribe(subscription: Subscription, fallback: optional<Listener>): Subscription;
    current(): optional<Listener>;
}

interface Echo +kotlin +objc +swift {
    echo(subscription: Subscription): optional<Listener>;
}
"""


@pytest.mark.parametrize(
    ("target", "path", "expected"),
    [
        ("kotlin", "kotlin/app/greetings/Subscription.kt", ("ListenerBinding.read(words, offset + 0, polyglueExchange)", "ListenerBinding.write(value.`listener`, polyglueExchange).copyInto(words, offset + 0)")),
        (
            "kotlin",
            "kotlin/app/greetings/HubBinding.kt",
            ("val polyglueExchange = polyglue.support.PolyGlueExchange.caller()", "return polyglueExchange.adopt({ polyglueExpectSubscription(polyglueResult, 0, polyglueResultBytes, polyglueExchange) }, { polyglueReadSubscription(polyglueResult, 0, polyglueResultBytes, polyglueExchange) })"),
        ),
        ("kotlin", "kotlin/app/greetings/EchoBinding.kt", ("val polyglueProvided = polyglue.support.PolyGlueExchange.implementation()", "provider.`echo`(polyglueReadSubscription(input, 0, inputBytes, polyglueProvided))")),
        ("kotlin", "greetings-kotlin.cpp", ("const auto kept = static_cast<::polyglue::Status>(polyglue_provider_retain(value.listener, &retained, nullptr));", "JniBridge::releaseGreetingsSubscription(output.data(), 0);", "JniBridge::releaseGreetingsOptionalListener(output.data(), 0);")),
        ("swift", "greetings.swift", ("try polyglueWithLent(value.listener) { polyglueView1 in", "listener: try polyglue_swift_greetings_listener_Proxy(provider: PolyGlueSupport.Provider(retaining: value.listener))")),
        ("objc", "objc/records-private.h", ("capture.lend(polyglue::ObjcInterface<greetings_listener_table>::lend(value, nullptr))", "polyglue::ObjcInterface<greetings_listener_table>::retain(value.value)")),
        ("objc", "objc/greetings-subscription.h", ("@protocol GreetingsListener;",)),
    ],
)
def test_managed_targets_pass_interface_references_inside_records_and_optionals(tmp_path, target, path, expected):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  kotlin: {package: app.greetings}\n  swift: {}\n  objc: {}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text(NESTED, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    source = (tmp_path / "out" / path).read_text(encoding="utf-8")

    for line in expected:
        assert line in source


def test_kotlin_async_operations_pass_interface_references(tmp_path):
    source = "interface Listener +cpp +kotlin { heard(): void; } interface Desk +cpp { async open(listener: Listener): Listener; } interface Relay +kotlin { async pass(listener: Listener): Listener; }"
    compiler(tmp_path, source).generate("kotlin", tmp_path / "out")
    desk = (tmp_path / "out/kotlin/app/greetings/DeskBinding.kt").read_text(encoding="utf-8")
    glue = (tmp_path / "out/greetings-kotlin.cpp").read_text(encoding="utf-8")

    assert "val polyglueExchange = polyglue.support.PolyGlueExchange.caller()" in desk
    assert "Binding_nativeFinish" not in glue.split("DeskBinding_nativeStart")[0].split("RelayBinding")[0]
    assert "const auto kept = static_cast<::polyglue::Status>(polyglue_provider_retain(value, &retained, nullptr));" in glue
    assert "(void)polyglue_private_greetings_relay_pass_complete_owned(completion, value);" in glue


SHARED_NESTED = """
interface Listener +cpp +dart +js { heard(topic: string): void; }

interface Watch +cpp { note(): int32; }

record Subscription { topic: string; watch: Watch; }

record Delivery { topic: string; listener: Listener; }

interface Echo +cpp +dart +js { bounce(subscription: Subscription): Subscription; }

interface Hub +cpp {
    subscribe(delivery: Delivery, fallback: optional<Listener>): int32;
    latest(): optional<Watch>;
    echo(echo: Echo, topic: string): Subscription;
}
"""


@pytest.mark.parametrize(
    ("target", "path", "expected", "absent"),
    [
        (
            "dart",
            "dart/lib/src/greetings_subscription.dart",
            ("Subscription readSubscription(Pointer<Uint64> words, int offset, DartByteValues values, PolyGlueExchange exchange) {", "polyglueReadWatch(exchange, words, offset + 1)", "polyglueWriteWatch(exchange, value.watch, words, offset + 1);", "import 'package:polyglue_support/polyglue_exchange.dart';"),
            (),
        ),
        ("dart", "dart/lib/src/greetings_delivery.dart", ("void writeDelivery(Delivery value, Pointer<Uint64> words, int offset, DartByteValues values, PolyGlueStatus invalid, PolyGlueExchange exchange) {", "import 'greetings_listener.dart';", "Delivery readDelivery(Pointer<Uint64> words, int offset"), ()),
        (
            "dart",
            "dart/lib/src/greetings_hub_adapter.dart",
            ("writeDelivery(polyglueArg1, input, 0, inputValues, PolyGlueStatus.invalidArgument, polyglueExchange);", "polyglueWriteListener(polyglueExchange, polygluePayload, input, 5 + 1);", "1 => polyglueReadWatch(polyglueExchange, output, 0 + 1)", "import 'greetings_watch_adapter.dart';"),
            (),
        ),
        ("dart", "dart/lib/src/greetings_echo_adapter.dart", ("final polyglueExchange = PolyGlueExchange.implementation(polyglueModuleBridge);", "writeSubscription(value, output, 0, outputValues, PolyGlueStatus.invalidDescriptor, polyglueExchange);"), ()),
        ("dart", "greetings-dart.cpp", ("WordBridge::releaseGreetingsSubscription(value);",), ()),
        (
            "wasm",
            "greetings.mjs",
            (
                "function polyglueReadSubscription(words, offset, values, exchange) {",
                'requireObject(polyglueField2, "Listener")',
                "const polyglueExchange = { bridge, implementation: true, lent: [] };",
                "polyglueWriteDelivery(polyglueArg1, input, 0, inputValues, PolyGlueStatus.InvalidArgument, polyglueExchange);",
                "decodeOptional(output[0], () => polyglueReadWatch(polyglueExchange, output, 0 + 1))",
            ),
            (),
        ),
    ],
)
def test_dart_and_javascript_pass_interface_references_inside_records_and_optionals(tmp_path, target, path, expected, absent):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  dart: {package: app_greetings}\n  wasm: {}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text(SHARED_NESTED, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    source = (tmp_path / "out" / path).read_text(encoding="utf-8")

    for line in expected:
        assert line in source

    for line in absent:
        assert line not in source


ASYNC_REFERENCES = """
interface Listener +cpp +dart +swift { heard(topic: string): void; }

interface Watch +cpp { note(): int32; }

interface Station +cpp { async tune(listener: Listener): Watch; }

interface Tuner +cpp +swift { async tune(listener: Listener): Watch; }

interface Factory +cpp +swift { static make(name: string, listener: Listener): Factory; ping(): int32; }
"""


def test_dart_async_calls_keep_lent_references_until_the_operation_completes(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  dart: {package: app_greetings}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text(ASYNC_REFERENCES.replace(" static make(name: string, listener: Listener): Factory;", ""), encoding="utf-8")
    Compiler.from_file(config).generate("dart", tmp_path / "out")
    station = (tmp_path / "out/dart/lib/src/greetings_station_adapter.dart").read_text(encoding="utf-8")
    glue = (tmp_path / "out/greetings-dart.cpp").read_text(encoding="utf-8")

    assert "Future<Watch> tune(Listener polyglueArg1) async {" in station
    assert "return await _bridge.invokeAsync(" in station
    assert "polyglueExchange.close();" in station
    assert "const auto kept = static_cast<::polyglue::Status>(polyglue_provider_retain(value, &retained, nullptr));" in glue
    assert "const auto delivered = deliver(words.data(), nullptr);" in glue


def test_swift_calls_async_operations_and_statics_of_interfaces_it_implements(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  swift: {}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text(ASYNC_REFERENCES, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "out")
    source = (tmp_path / "out/greetings.swift").read_text(encoding="utf-8")

    assert "public enum FactoryStatics {" in source
    assert "public static func make(name: Swift.String, listener: any Listener & Swift.Sendable) throws -> any Factory & Swift.Sendable {" in source
    assert "    public func tune(listener: any Listener & Swift.Sendable) async throws -> Watch {" in source
    assert "        let owner = self.polyglueProvider.borrow()\n        let context = try ServiceRegistry.context()" in source
    assert "defer { withExtendedLifetime(polyglueLent1) {} }" in source
    assert "PolyGlueSupport.AsyncNotification.materialize(cookie) { () throws -> Watch in try Watch(provider: PolyGlueSupport.Provider(retaining: value)) }" in source
    assert "let input1: any Listener & Swift.Sendable = try polyglue_swift_greetings_listener_Proxy(provider: PolyGlueSupport.Provider(retaining: arg1))" in source
    assert "try polyglueWithLent(value) { native in" in source


def test_swift_statics_use_the_name_the_analysis_reserves(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  swift: {}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text("interface Factory +cpp +swift { static make(): Factory; ping(): int32; } record FactoryStatics { count: int32; }", encoding="utf-8")

    with pytest.raises(SemanticError, match="greetings.FactoryStatics is reserved for the static operations of Factory"):
        Compiler.from_file(config).generate("swift", tmp_path / "out")


PURE_STATIC = "interface CalculatorFixture +cpp { static setService(): void; static verify(): int32; }"


@pytest.mark.parametrize(
    ("target", "path", "expected", "absent"),
    [
        ("c", "fix.h", ("fix_calculator_fixture_set_service(polyglue_error_details **details)",), ("fix_calculator_fixture_service_key", "fix_calculator_fixture_bind", "fix_calculator_fixture_table")),
        ("cpp", "fix.hpp", ("CalculatorFixture() = delete;", "static int32_t verify();"), ("CalculatorFixtureProxy", "ServiceTraits<::app::CalculatorFixture>", "polyglue_holder_fix_calculator_fixture")),
        ("swift", "fix.swift", ("public enum CalculatorFixture {", "public static func verify() throws -> Swift.Int32 {"), ("extension ServiceRegistry", "polyglueLend")),
        ("objc", "objc/fix-calculator-fixture.h", ("+ (BOOL)setServiceWithError:",), ("CalculatorFixtureService", "initWithPolyglueOwner")),
        ("objc", "objc/fix-calculator-fixture.mm", ("@implementation FixCalculatorFixture\n",), ("ObjcInterface<", "service_key")),
        ("kotlin", "kotlin/app/fix/CalculatorFixture.kt", ("public object CalculatorFixture {",), ("companion", "AutoCloseable")),
        ("kotlin", "kotlin/app/fix/CalculatorFixtureBinding.kt", ("private external fun nativeStatic(",), ("nativeGet", "Proxy", "ServiceRegistry")),
        ("kotlin", "fix-kotlin.cpp", ("CalculatorFixtureBinding_nativeStatic",), ("CalculatorFixtureBinding_nativeGet", "service_key")),
        ("dart", "dart/lib/src/fix_calculator_fixture_adapter.dart", ("static int verify() => polyglueStaticCalculatorFixtureVerify();", "import 'dart:ffi';"), ("_Proxy", "void release();", "polyglue_exchange.dart")),
        ("dart", "dart/lib/src/service_registry.dart", (), ("CalculatorFixture",)),
        ("dart", "fix-dart.cpp", ("polyglue_dart_invoke_fix_calculator_fixture_verify",), ("polyglue_dart_service_get_fix_calculator_fixture",)),
        ("wasm", "fix.mjs", ('export class CalculatorFixture {\n    constructor() {\n        throw new globalThis.TypeError("CalculatorFixture has only static operations");', "_polyglue_wasm_static_fix_calculator_fixture_verify"), ("polyglueProxyCalculatorFixture", "polyglueServiceKey]", "polyglueCodecKey]")),
        ("wasm", "fix.d.mts", ("export declare class CalculatorFixture {\n    private constructor();\n    static setService(): void;\n    static verify(): number;\n}",), ("static readonly [serviceBrand]", "CalculatorFixtureStatics")),
        ("wasm", "fix-wasm.cpp", ("polyglue_wasm_static_fix_calculator_fixture_verify",), ("polyglue_wasm_service_get_fix_calculator_fixture",)),
    ],
)
def test_pure_static_interfaces_have_no_service_slot_proxy_or_provider(tmp_path, target, path, expected, absent):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: fix}\nsources: [fix.idl]\ntargets:\n  c: {}\n  cpp: {namespace: app}\n  swift: {}\n  objc: {}\n  kotlin: {package: app.fix}\n  dart: {package: app_fix}\n  wasm: {}\n", encoding="utf-8")
    (tmp_path / "fix.idl").write_text(PURE_STATIC, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    source = read_header(tmp_path / "out" / path)

    for line in expected:
        assert line in source

    for line in absent:
        assert line not in source
