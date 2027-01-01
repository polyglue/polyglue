from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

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


def test_cpp_declares_static_operations_that_the_app_defines(tmp_path):
    files = compiler(tmp_path).generate("cpp", tmp_path / "cpp")
    greeter = (tmp_path / "cpp/cpp/greetings/Greeter.hpp").read_text(encoding="utf-8")
    bridge = (tmp_path / "cpp/bridge/common/greetings/Greeter.hpp").read_text(encoding="utf-8")

    assert "    static std::shared_ptr<Greeter> create(std::string prefix);\n\n    static std::int32_t version();\n" in greeter
    assert 'StaticMethod<"greetings.Greeter.create", &app::Greeter::create>' in bridge
    assert {name.split("/")[0] for name in files} == {"bridge", "cpp"}


@pytest.mark.parametrize(("target", "source", "message"), [("objc", "interface Greeter +cpp +objc { static create(): Greeter; greet(): string; }", "Objective-C calls static operations only")])
def test_unsupported_direct_calls_fail_before_writing(tmp_path, target, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate(target, tmp_path / "out")

    assert raised.value.code == "NATIVE_UNSUPPORTED"
    assert not (tmp_path / "out").exists()


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("interface Greeter +cpp { static prototype(): string; greet(): string; }", "WASM_NAME_COLLISION", "JavaScript classes reserve the static name prototype"),
        ("interface Greeter +cpp { static make(): Greeter; constructor(): string; }", "WASM_NAME_COLLISION", "JavaScript objects reserve the method name: Greeter.constructor"),
    ],
)
def test_wasm_rejects_unsupported_direct_calls_before_writing(tmp_path, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source).generate("wasm", tmp_path / "out")

    assert raised.value.code == code
    assert not (tmp_path / "out").exists()


PURE_STATIC = "interface CalculatorFixture +cpp { static setService(): void; static verify(): int32; }"


@pytest.mark.parametrize(
    ("target", "path", "expected", "absent"),
    [
        ("c", "c/fix/*.h", ("fix_calculator_fixture_set_service(polyglue_error_details **details);",), ("fix_calculator_fixture_ref", "fix_calculator_fixture_implement", "fix_calculator_fixture_table")),
        ("cpp", "cpp/fix/*.hpp", ("CalculatorFixture() = delete;", "static std::int32_t verify();"), ("virtual",)),
        ("cpp", "bridge/common/fix/*", ("struct CalculatorFixtureMethods {",), ("CalculatorFixtureProxy", "Interface<app::CalculatorFixture>")),
        ("objc", "objc/fix-calculator-fixture.h", ("+ (BOOL)setServiceWithError:",), ("PolyGlueObject",)),
        ("objc", "objc/internal/fix-calculator-fixture.mm", ("@implementation FixCalculatorFixture\n",), ("InterfaceBinding", "Proxy")),
        ("dart", "dart/lib/src/calculator_fixture.dart", ("abstract final class CalculatorFixtureProxy {", "static int verify() => _verify(null, []);"), ("InterfaceCodec", "extends Proxy")),
        ("dart", "dart/lib/app_fix.dart", ("export 'src/calculator_fixture.dart' show CalculatorFixture;",), ("Service",)),
        ("wasm", "js/fix.mjs", ("module.statics(CalculatorFixture, {", 'method("fix_calculator_fixture_verify", [], int32)'), ("module.interface(", "module.class(")),
        ("wasm", "js/fix.d.mts", ("export abstract class CalculatorFixture {\n    protected constructor();\n    static setService(): void;\n    static verify(): number;\n}",), ("export interface",)),
    ],
)
def test_pure_static_interfaces_have_no_service_slot_proxy_or_provider(tmp_path, target, path, expected, absent):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: fix}\nsources: [fix.idl]\ntargets:\n  c: {}\n  cpp: {namespace: app}\n  swift: {}\n  objc: {}\n  kotlin: {package: app.fix}\n  dart: {package: app_fix}\n  wasm: {}\n", encoding="utf-8")
    (tmp_path / "fix.idl").write_text(PURE_STATIC, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    files = sorted((tmp_path / "out").glob(path))
    source = "\n".join(file.read_text(encoding="utf-8") for file in files)

    assert files

    for line in expected:
        assert line in source

    for line in absent:
        assert line not in source


def test_a_managed_implementation_receives_and_returns_interface_references(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: greetings}\nsources: [greetings.idl]\ntargets:\n  dart: {package: app_greetings}\n", encoding="utf-8")
    (tmp_path / "greetings.idl").write_text("interface Greeter +cpp { static create(): Greeter; greet(name: string): string; }\ninterface Relay { forward(greeter: Greeter): Greeter; }", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("dart", tmp_path / "out")
    source = (tmp_path / "out/dart/lib/src/relay.dart").read_text(encoding="utf-8")

    assert "(_forward, (object, arguments) => object.forward(arguments[0]))," in source and "Greeter forward(Greeter greeter) => _forward(this, [greeter]);" in source
