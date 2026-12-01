from pathlib import Path

import pytest
from generated_files import body

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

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
    greeter = (src / "polyglue_greetings_interface_greeter.dart").read_text(encoding="utf-8")
    greeter_adapter = (src / "polyglue_greetings_interface_greeter_adapter.dart").read_text(encoding="utf-8")
    listener = (src / "polyglue_greetings_interface_listener.dart").read_text(encoding="utf-8")
    listener_adapter = (src / "polyglue_greetings_interface_listener_adapter.dart").read_text(encoding="utf-8")
    bindings = (src / "native_bindings.dart").read_text(encoding="utf-8")
    glue = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")

    assert body(greeter) == "export 'polyglue_greetings_interface_greeter_adapter.dart' show Greeter;\n"
    assert "abstract final class Greeter {" in greeter_adapter
    assert "static Greeter create(String prefix) => polyglueStaticGreeterCreate(prefix);" in greeter_adapter
    assert "bridge.invokeStatic('polyglue_dart_invoke_polyglue_greetings_static_greeter_create', 1, true, 4, false" in greeter_adapter
    assert "polyglueReadGreeter(polyglueExchange, output, 0)" in greeter_adapter
    assert "polyglueWriteListener(polyglueExchange, _arg1, input, 0);" in greeter_adapter
    assert "polyglueWriteGreeter(polyglueExchange, _arg1, input, 0);" in greeter_adapter
    assert "final class _Proxy extends Greeter {" in greeter_adapter
    assert "void close() => _owner.close();" in greeter_adapter
    assert "DartDispatch dispatchGreeter" not in greeter_adapter
    assert "import 'polyglue_greetings_interface_greeter.dart';" not in greeter_adapter
    assert "abstract interface class Listener {" in listener
    assert "static int shared() => polyglueStaticListenerShared();" in listener
    assert "import 'polyglue_greetings_interface_listener_adapter.dart';" in listener
    assert "owner = exchange.bridge.bindProvider('polyglue_dart_bind_polyglue_greetings_interface_listener', dispatchListener(value));" in listener_adapter
    assert "polyglueReadListener" not in listener_adapter
    assert "if (T == Listener) {" in bindings and "if (T == Greeter) {\n            _bridge.setService" not in bindings
    assert "import 'polyglue_greetings_interface_greeter.dart';" not in bindings
    assert "polyglue_dart_invoke_polyglue_greetings_static_greeter_create(polyglue_dart::Attachment* attachment, const std::uint64_t* arguments" in glue
    assert "polyglue_greetings_static_greeter_version(&value, details);" in glue
    assert "polyglue_dart_bind_polyglue_greetings_interface_listener(" in glue
    assert "polyglue_dart_service_set_polyglue_greetings_interface_greeter(" not in glue
    assert "polyglue_dart_service_set_polyglue_greetings_interface_store(" in glue


@pytest.mark.parametrize(
    ("source", "message"), [("interface Listener +cpp +dart { heard(): int32; } interface Desk +cpp { listener(): Listener; }", "Dart can implement Listener"), ("interface Listener +cpp +dart { heard(): int32; } interface Relay +dart { forward(listener: Listener): void; }", "Dart can implement Listener")]
)
def test_dart_rejects_unsupported_direct_calls_before_writing(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate("dart", tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"
    assert not (tmp_path / "out").exists()
