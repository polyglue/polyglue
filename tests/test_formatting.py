from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.formatting import Formatting
from polyglue.semantic_error import SemanticError

SOURCE = "enum Mode { Idle = 0, Busy = 1 } record Value { mode: Mode; count: uint32; } interface Store { read(): Value; }"


def generate(path: Path, target: str, settings: str) -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    (path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}targets:\n  {target}: {{}}\n", encoding="utf-8")
    Compiler.from_file(path / "module.yaml").generate(target, path / "out")
    return path / "out"


def rescaled(before: str, after: str, unit: int, step: int) -> bool:
    pairs = list(zip(before.split("\n"), after.split("\n"), strict=True))
    return all(new.lstrip(" ") == old.lstrip(" ") and len(new) - len(new.lstrip(" ")) == (len(old) - len(old.lstrip(" "))) // unit * step + (len(old) - len(old.lstrip(" "))) % unit for old, new in pairs if old.strip())


def rendered(root: Path) -> dict[str, bytes]:
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in sorted(root.rglob("*")) if path.is_file() and not {"support", "dart-support"} & set(path.parts) and path.name != "polyglue-manifest.json"}


@pytest.mark.parametrize("target", ["cpp", "swift", "kotlin", "dart", "wasm"])
def test_unset_formatting_keeps_the_output_byte_identical(tmp_path, target):
    plain = rendered(generate(tmp_path / "plain", target, ""))
    empty = rendered(generate(tmp_path / "empty", target, "formatting: {}\n"))

    assert plain == empty


def test_indentation_line_endings_and_final_newline_follow_the_settings(tmp_path):
    plain = rendered(generate(tmp_path / "plain", "cpp", ""))
    two = rendered(generate(tmp_path / "two", "cpp", "formatting: {indent: 2, line_endings: crlf, final_newline: false}\n"))
    header = plain["polyglue-native.hpp"].decode("utf-8")
    reformatted = two["polyglue-native.hpp"].decode("utf-8")

    assert "\n        " in header
    assert rescaled(header.removesuffix("\n"), reformatted.replace("\r\n", "\n"), 4, 2)
    assert "\r\n" in reformatted and not reformatted.endswith("\r\n")
    assert "\n   public:" in header and "\r\n   public:" in reformatted
    assert two["polyglue-abi.json"] == plain["polyglue-abi.json"].replace(b"\n", b"\r\n").removesuffix(b"\r\n")


def test_tabs_replace_whole_levels_and_a_target_setting_wins_over_the_module(tmp_path):
    root = generate(tmp_path / "tabs", "swift", "formatting: {indent_style: spaces, indent: 3}\n")
    module = (root / "polyglue-native.swift").read_text(encoding="utf-8")
    config = tmp_path / "tabs/module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\nformatting: {indent: 3}\ntargets:\n  swift: {formatting: {indent_style: tabs}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "tabbed")
    tabbed = (tmp_path / "tabbed/polyglue-native.swift").read_text(encoding="utf-8")

    assert "\n   " in module and "\n    " not in module.replace("\n      ", "")
    assert "\n\t" in tabbed and "\n    " not in tabbed


def test_dart_rescales_its_two_space_step_and_keeps_yaml_indentation(tmp_path):
    plain = rendered(generate(tmp_path / "plain", "dart", ""))
    wide = rendered(generate(tmp_path / "wide", "dart", "formatting: {indent: 4}\n"))
    pubspec = next(name for name in plain if name.endswith("pubspec.yaml"))
    sources = [name for name in plain if name.endswith(".dart")]

    assert wide[pubspec] == plain[pubspec]
    assert sources and all(rescaled(plain[name].decode("utf-8"), wide[name].decode("utf-8"), 2, 4) for name in sources)


def test_formatting_keeps_alignment_below_one_step_and_blank_lines():
    formatting = Formatting(indent=2)

    assert formatting.apply("a.hpp", b"class A {\n   public:\n        int x;\n\n}\n") == b"class A {\n   public:\n    int x;\n\n}\n"
    assert Formatting(final_newline=True).apply("a.h", b"int x;") == b"int x;\n"
    assert Formatting(line_endings="lf").apply("a.h", b"") == b""


@pytest.mark.parametrize(
    ("settings", "message"),
    [
        ("{indent: 0}", "formatting.indent must be an integer from 1 to 8"),
        ("{indent: true}", "formatting.indent must be an integer from 1 to 8"),
        ("{indent_style: wide}", "formatting.indent_style must be spaces or tabs"),
        ("{line_endings: cr}", "formatting.line_endings must be lf or crlf"),
        ("{final_newline: maybe}", "formatting.final_newline must be true or false"),
        ("{brace_style: allman}", "brace_style"),
    ],
)
def test_invalid_formatting_settings_fail_before_writing(tmp_path, settings, message):
    with pytest.raises(SemanticError) as raised:
        generate(tmp_path / "bad", "cpp", f"formatting: {settings}\n")

    assert message in str(raised.value)
    assert not (tmp_path / "bad/out").exists()
