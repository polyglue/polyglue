from pathlib import Path

from swift_output import swift_text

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


def test_managed_targets_carry_details_in_both_directions(tmp_path):
    swift = swift_text(generate(tmp_path, "swift"))
    # The support names the operation on both sides, so the bridge only hands the details on.
    assert "ListenerBridge.answer(cookie, details) { object in" in swift and ", details) }" in swift
