from pathlib import Path

import pytest
from generated_files import body

from polyglue.compiler import Compiler

GREETINGS = """
record Greeting { text: string; count: int32; }

interface Greeter +cpp {
    static create(prefix: string): Greeter;
    static version(): int32;
    greet(name: string): Greeting;
    announce(listener: Listener, name: string): int32;
    forward(greeter: Greeter): void;
}

interface Listener +cpp +dart {
    static shared(): int32;
    onGreeting(greeting: Greeting): void;
}

interface Store {
    count(): int32;
}
"""


def compiler(root: Path, source: str = GREETINGS) -> Compiler:
    config = root / "module.yaml"
    config.write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  cpp: {namespace: app}\n  dart: {package: app_greetings}\n", encoding="utf-8")
    (root / "greetings.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_dart_calls_static_operations_and_implements_only_its_marked_interfaces(tmp_path):
    compiler(tmp_path).generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    greeter = (src / "greetings_greeter.dart").read_text(encoding="utf-8")
    greeter_adapter = (src / "greetings_greeter_adapter.dart").read_text(encoding="utf-8")
    listener = (src / "greetings_listener.dart").read_text(encoding="utf-8")
    listener_adapter = (src / "greetings_listener_adapter.dart").read_text(encoding="utf-8")
    bindings = (src / "service_registry.dart").read_text(encoding="utf-8")
    glue = (tmp_path / "dart/greetings-dart.cpp").read_text(encoding="utf-8")

    assert body(greeter) == "export 'greetings_greeter_adapter.dart' show Greeter;\n"
    assert "abstract base class Greeter {" in greeter_adapter
    assert "static Greeter create(String prefix) => polyglueStaticGreeterCreate(prefix);" in greeter_adapter
    assert "bridge.invokeStatic('polyglue_dart_invoke_greetings_greeter_create', 1, true, 4, false" in greeter_adapter
    assert "polyglueReadGreeter(polyglueExchange, output, 0)" in greeter_adapter
    assert "polyglueWriteListener(polyglueExchange, polyglueArg1, input, 0);" in greeter_adapter
    assert "polyglueWriteGreeter(polyglueExchange, polyglueArg1, input, 0);" in greeter_adapter
    assert "final class _GreeterProxy extends Greeter implements NativeReference {" in greeter_adapter
    assert "void release() => _owner.release();" in greeter_adapter
    assert "DartDispatch dispatchGreeter" not in greeter_adapter
    assert "import 'greetings_greeter.dart';" not in greeter_adapter
    assert "abstract interface class Listener {" in listener
    assert "static int shared() => polyglueStaticListenerShared();" in listener
    assert "import 'greetings_listener_adapter.dart';" in listener
    assert "owner = polyglueBindListener(exchange.bridge, value);" in listener_adapter and "return bridge.bindProvider('polyglue_dart_bind_greetings_listener', value, dispatchListener(value));" in listener_adapter
    assert "if (T == Listener) {" in bindings and "if (T == Greeter) {\n            polyglueModuleBridge.setService" not in bindings
    assert "import 'greetings_greeter.dart';" not in bindings
    assert "polyglue_dart_invoke_greetings_greeter_create(polyglue::dart::Attachment* attachment, const std::uint64_t* arguments" in glue
    assert "greetings_greeter_version(&value, details);" in glue
    assert "polyglue_dart_bind_greetings_listener(" in glue
    assert "polyglue_dart_service_put_greetings_greeter(" not in glue
    assert "polyglue_dart_service_put_greetings_store(" in glue


# Only a static call that reads or writes a call word by index needs dart:ffi, and an unused import fails dart analyze.
@pytest.mark.parametrize(("statics", "imported"), [("static play(url: string): void;", False), ("static tag(id: uuid): void;", False), ("static position(): float64;", True), ("static label(): optional<string>;", True), ("static id(): uuid;", True)])
def test_a_static_only_dart_adapter_imports_ffi_only_for_indexed_words(tmp_path, statics, imported):
    compiler(tmp_path, f"interface Fixture +cpp {{ {statics} }}").generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/greetings_fixture_adapter.dart").read_text(encoding="utf-8")

    assert ("import 'dart:ffi';" in adapter) is imported


# A static async call is an extension method of the bridge, so a static-only adapter must import the bridge library for it to resolve.
@pytest.mark.parametrize(("statics", "imported"), [("static play(url: string): void;", False), ("static async forecast(days: int32): string;", True)])
def test_a_static_only_dart_adapter_imports_the_bridge_for_static_async_calls(tmp_path, statics, imported):
    compiler(tmp_path, f"interface Fixture +cpp {{ {statics} }}").generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/greetings_fixture_adapter.dart").read_text(encoding="utf-8")

    assert ("import 'package:polyglue_support/dart_bridge.dart';" in adapter) is imported


# A reference to an interface Dart may implement returns Dart's own object, and any other reference becomes the most derived proxy its provider advertises.
def test_dart_reads_references_to_interfaces_it_implements_as_its_own_object_or_the_most_derived_proxy(tmp_path):
    source = "interface Listener +cpp +dart { hear(): int32; } interface LoudListener : Listener +cpp { shout(): int32; } interface Desk +cpp { kept(): Listener; }"
    compiler(tmp_path, source).generate("dart", tmp_path / "out")
    adapter = (tmp_path / "out/dart/lib/src/greetings_listener_adapter.dart").read_text(encoding="utf-8")

    own = adapter.index("case final Listener own) {")
    derived = adapter.index("if (bridge.supports(owner, 'polyglue_dart_supports_greetings_loud_listener')) {\n        return makeLoudListenerProxy(bridge, owner);")

    assert own < derived < adapter.index("return _ListenerProxy(bridge, owner);")
    assert "import 'greetings_loud_listener_adapter.dart';" in adapter
