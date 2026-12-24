from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.formatting import OPTION_TARGETS, Formatting
from polyglue.semantic_error import SemanticError
from polyglue.source_scanner import SourceScanner
from polyglue.source_span import SourceSpan
from polyglue.source_syntax import SourceSyntax

SPAN = SourceSpan("module.yaml", 1, 1, 1, 1, 0, 0)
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
    return {path.relative_to(root).as_posix(): path.read_bytes() for path in sorted(root.rglob("*")) if path.is_file() and not {"support", "dart-support", "flutter-support", "polyglue_support"} & set(path.parts) and path.name != "polyglue-manifest.json"}


def test_unset_formatting_keeps_the_output_byte_identical(tmp_path):
    plain = rendered(generate(tmp_path / "plain", "dart", ""))
    empty = rendered(generate(tmp_path / "empty", "dart", "formatting: {}\n"))

    assert plain == empty


def test_indentation_line_endings_and_final_newline_follow_the_settings(tmp_path):
    plain = rendered(generate(tmp_path / "plain", "cpp", ""))
    two = rendered(generate(tmp_path / "two", "cpp", "formatting: {indent: 2, line_endings: crlf, final_newline: false}\n"))
    header = plain["demo/store.hpp"].decode("utf-8")
    reformatted = two["demo/store.hpp"].decode("utf-8")

    assert "\n        " in header
    assert rescaled(header.removesuffix("\n"), reformatted.replace("\r\n", "\n"), 4, 2)
    assert "\r\n" in reformatted and not reformatted.endswith("\r\n")
    assert "\n   public:" in header and "\r\n   public:" in reformatted
    assert two["polyglue-abi.json"] == plain["polyglue-abi.json"].replace(b"\n", b"\r\n").removesuffix(b"\r\n")


def test_tabs_replace_whole_levels_and_a_target_setting_wins_over_the_module(tmp_path):
    root = generate(tmp_path / "tabs", "swift", "formatting: {indent_style: spaces, indent: 3}\n")
    module = (root / "demo.swift").read_text(encoding="utf-8")
    config = tmp_path / "tabs/module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\nformatting: {indent: 3}\ntargets:\n  swift: {formatting: {indent_style: tabs}}\n", encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "tabbed")
    tabbed = (tmp_path / "tabbed/demo.swift").read_text(encoding="utf-8")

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

    assert formatting.apply("a.hpp", b"class A {\n   public:\n        int x;\n\n}\n", SPAN) == b"class A {\n   public:\n    int x;\n\n}\n"
    assert Formatting(final_newline=True).apply("a.h", b"int x;", SPAN) == b"int x;\n"
    assert Formatting(line_endings="lf").apply("a.h", b"", SPAN) == b""


@pytest.mark.parametrize(
    ("settings", "message"),
    [
        ("{indent: 0}", "formatting.indent must be an integer from 1 to 8"),
        ("{indent: true}", "formatting.indent must be an integer from 1 to 8"),
        ("{indent_style: wide}", "formatting.indent_style must be spaces or tabs"),
        ("{line_endings: cr}", "formatting.line_endings must be lf or crlf"),
        ("{final_newline: maybe}", "formatting.final_newline must be true or false"),
        ("{brace_style: allman}", "formatting.brace_style must be same_line or next_line"),
        ("{line_length: 79}", "formatting.line_length must be an integer from 80 to 320"),
        ("{line_length: true}", "formatting.line_length must be an integer from 80 to 320"),
        ("{max_blank_lines: 3}", "formatting.max_blank_lines must be an integer from 0 to 2"),
        ("{max_blank_lines: one}", "formatting.max_blank_lines must be an integer from 0 to 2"),
        ("{quotes: smart}", "formatting.quotes must be single or double"),
        ("{quotes: [single]}", "formatting.quotes must be single or double"),
        ("{sort_imports: path}", "formatting.sort_imports must be true or false"),
        ("{quotes: single}", "formatting.quotes cannot apply to the cpp target. Set it under targets.<target>.formatting of the targets that honor it: dart, flutter, wasm, javascript, typescript, python"),
        ("{sort_imports: true}", "formatting.sort_imports cannot apply to the cpp target"),
    ],
)
def test_invalid_formatting_settings_fail_before_writing(tmp_path, settings, message):
    with pytest.raises(SemanticError) as raised:
        generate(tmp_path / "bad", "cpp", f"formatting: {settings}\n")

    assert message in str(raised.value)
    assert not (tmp_path / "bad/out").exists()


RICH = """
enum Mode { Idle = 0, Busy = 1 }
record Value { mode: Mode; count: uint32; label: string = "it's \\"{x}\\" // no /* comment */"; note: optional<string>; }
interface Watcher { seen(value: Value, count: int32, label: string, urgent: bool, note: optional<string>): bool; }
interface Store +cpp {
    static create(): Store;
    read(): Value;
    async load(name: string, first: int32, second: int32, third: int32, note: optional<string>): list<Value>;
    watch(watcher: Watcher): void;
}
"""
OWN = {
    "c": (".h",),
    "cpp": (".hpp", ".h", ".cpp"),
    "swift": (".swift",),
    "objc": (".h", ".mm"),
    "java": (".java", ".h", ".cpp"),
    "kotlin": (".kt", ".h", ".cpp"),
    "dart": (".dart", ".h", ".cpp"),
    "wasm": (".mjs", ".mts", ".h", ".cpp"),
    "javascript": (".mjs", ".mts"),
    "typescript": (".mjs", ".mts"),
    "python": (".py", ".h", ".cpp"),
    "csharp": (".cs", ".h", ".cpp"),
    "flutter": (".dart",),
}


def tokens(name: str, text: str) -> list[str]:
    syntax = SourceSyntax.of(name)
    assert syntax is not None
    return [token.text for token in SourceScanner(syntax, name, text, SPAN).tokens() if token.kind not in {"space", "newline"}]


def generate_rich(root: Path, target: str, settings: str) -> dict[str, str]:
    root.mkdir()
    (root / "demo.idl").write_text(RICH, encoding="utf-8")
    extra = {"javascript": "  wasm: {}\n", "typescript": "  wasm: {}\n", "flutter": "  dart: {}\n"}.get(target, "")
    package = "module: demo, " if target in {"javascript", "typescript"} else ""
    (root / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n{extra}  {target}: {{{package}formatting: {settings}}}\n", encoding="utf-8")
    Compiler.from_file(root / "module.yaml").generate(target, root / "out")
    return {name: contents.decode("utf-8") for name, contents in rendered(root / "out").items() if SourceSyntax.of(name) is not None}


@pytest.mark.parametrize(("option", "value"), [("line_length", "80"), ("max_blank_lines", "0"), ("brace_style", "next_line"), ("brace_style", "same_line"), ("quotes", "single"), ("quotes", "double"), ("sort_imports", "true")])
@pytest.mark.parametrize("target", sorted(OWN))
def test_every_option_changes_the_layout_only_or_fails(tmp_path, target, option, value):
    if target not in OPTION_TARGETS.get(option, OWN):
        with pytest.raises(SemanticError, match=f"formatting.{option} cannot apply to the {target} target") as raised:
            generate_rich(tmp_path / "bad", target, f"{{{option}: {value}}}")

        assert raised.value.code == "CONFIG_VALUE"
        assert not (tmp_path / "bad/out").exists()
        return

    plain = generate_rich(tmp_path / "plain", target, "{}")
    changed = generate_rich(tmp_path / "changed", target, f"{{{option}: {value}}}")
    # The templates of a language already follow one of the two styles, so a style is compared with the other one.
    opposite = {"same_line": "{brace_style: next_line}", "next_line": "{brace_style: same_line}", "single": "{quotes: double}", "double": "{quotes: single}"}.get(value)
    other = generate_rich(tmp_path / "other", target, opposite) if opposite is not None else plain

    # The option reaches each language of the bundle that has something to change, and it moves no text from one token to another.
    assert plain.keys() == changed.keys()
    assert any(changed[name] != other[name] for name in changed if name.endswith(OWN[target][0]))

    for name, text in changed.items():
        before, after = tokens(name, plain[name]), tokens(name, text)

        if option == "sort_imports":
            assert sorted(before) == sorted(after)
        elif option == "quotes":
            assert [token.replace("'", '"') for token in before] == [token.replace("'", '"') for token in after]
        else:
            assert before == after

        if option == "max_blank_lines":
            assert "\n\n" not in text


def layout(name: str, text: str, **options: int | str | bool) -> str:
    return Formatting(**options).apply(name, text.encode("utf-8"), SPAN).decode("utf-8")


@pytest.mark.parametrize(
    ("name", "text"),
    [
        ("a.cpp", 'auto a = R"x(f(1, 2) " )" {\n\n\n)x";\nauto b = u8"a, {" "\\", {";\nint c = 1\'000\'000;\n'),
        ("a.cpp", "#define PAIR(a, b) \\\n    a, \\\n\n#define TEXT(a) /* one /*,\n\n\n two /* */ a\n// a comment, \\\n\n"),
        ("a.swift", 'let a = #"f(1, "x", \\#(g("}", 2)))"#\nlet b = """\nf(1, {\n\n\n"""\n/* a /* b, */\n\n\n{ */\n#if DEBUG && canImport(A, B)\n#endif\n'),
        ("a.kt", 'val a = "${f("}", 2)}, {"\nval b = """a, \\\n\n\n {""""\nval `c, d` = \'"\'\n'),
        ("a.dart", "var a = r'\\';\nvar b = '${f('}', {1: 2})}, {';\nvar c = \"\"\"a,\n\n\n'{\"\"\";\n"),
        ("a.cs", 'var a = @"a, ""b"", \\";\nvar b = $"{{ {F("}", 2)}, {{";\nvar c = $$"""a, {{F(1, "x")}} {\n\n\n""";\nvar d = $@"{F(1)}\n\n\n";\nvar e = @"""a, "" b\n\n\n";\nvar f = @$"""{F(1)}, "" b";\n'),
        ("a.h", "+ (void)f:(int)a NS_SWIFT_NAME(init(first:second:));\n- (void)g NS_SWIFT_ASYNC_NAME(getter:g(self:));\n"),
        ("a.mjs", "const a = `f(1, ${g(`}`, { b: 2 })}, {\n\n\n`;\nconst c = /[/\"],{2,3}\\//g.test(d) / 2;\nreturn /'/;\n"),
        ("a.py", 'a = f\'{g("}", {1: 2})}, {{\'\nb = rb\'\\\', \'\nc = """a,\n\n\n("""\n'),
        ("a.java", "/* a, /* {\n\n\n*/ int b;\n"),
        ("a.java", 'var a = "\\", {";\nvar b = """\n  a, \\""" {\n\n\n  """;\nchar c = \'"\';\n'),
    ],
)
def test_literals_comments_and_directives_keep_their_text(name, text):
    literal = [token for token in tokens(name, text) if len(token) > 1 and not token.isalnum()]

    for options in ({"line_length": 1}, {"max_blank_lines": 0}, {"brace_style": "next_line"}, {"brace_style": "same_line"}):
        changed = layout(name, text, **options)
        assert tokens(name, changed) == tokens(name, text)
        assert all(token in changed for token in literal)


def test_long_lines_break_where_a_new_line_means_nothing():
    text = "    call(first, second(third, fourth), fifth);  // a, b\n"
    assert layout("a.cpp", text, line_length=36) == "    call(first,\n            second(third, fourth),\n            fifth);  // a, b\n"
    assert layout("a.cpp", text, line_length=35, indent=2, indent_style="tabs") == "\tcall(first,\n\t\t\tsecond(third, fourth),\n\t\t\tfifth);  // a, b\n"
    assert layout("a.kt", "val ready = first && second || third\n", line_length=20) == "val ready = first &&\n        second ||\n        third\n"
    assert layout("a.cpp", "void take(Value&& value) const&;\n", line_length=10) == "void take(\n        Value&& value) const&;\n"
    assert layout("a.cpp", "run();  // a, very long comment\nrun(  // a, comment\n);\n", line_length=10) == "run();  // a, very long comment\nrun(  // a, comment\n);\n"
    # Python reads a new line as the end of a statement outside brackets, also after a comma.
    assert layout("a.py", "first, second = pair[0], call(one, two)\n", line_length=10) == "first, second = pair[0], call(\n        one,\n        two)\n"


def test_braces_follow_the_style_and_values_keep_theirs():
    same = """class A {
    void f() const {
        if (a) {
            run([&]() {
                go();
            });
        } else {
            x = {
                1,
            };
        }

        @try {
        } @catch (E e) {
        }

        auto g = [x]() -> int {
            return 1;
        };
        case 1: { f(); } if (b) { // note
        }
    }
};
"""
    split = """class A
{
    void f() const
    {
        if (a)
        {
            run([&]() {
                go();
            });
        }
        else
        {
            x = {
                1,
            };
        }

        @try
        {
        }
        @catch (E e)
        {
        }

        auto g = [x]() -> int
        {
            return 1;
        };
        case 1: { f(); } if (b) { // note
        }
    }
};
"""
    assert layout("a.mm", same, brace_style="next_line") == split
    assert layout("a.mm", split, brace_style="same_line") == same
    arrow = "final a = (x) => {\n  1,\n};\nfinal b = () -> {\n};\n{\n  f();\n}\n)\n"
    assert layout("a.dart", arrow, brace_style="next_line") == arrow
    # A directive ends with its line, and a comment would swallow the brace.
    alone = "#if A\n{\n// note\n{\n}\n}\nf()  \n{\n}\n"
    assert layout("a.cpp", alone, brace_style="same_line") == alone.replace("f()  \n{", "f() {")


def test_a_dart_handler_of_one_type_follows_the_brace_style():
    same = "try {\n  f();\n} on StateError catch (e) {\n  g();\n}\n"
    split = "try\n{\n  f();\n}\non StateError catch (e)\n{\n  g();\n}\n"
    assert layout("a.dart", same, brace_style="next_line") == split
    assert layout("a.dart", split, brace_style="same_line") == same


# Python needs an empty __init__.py to stay empty, so a final newline is added only to a source with text.
def test_an_empty_source_stays_empty():
    assert layout("__init__.py", "", final_newline=True) == ""
    assert layout("a.py", "a = 1", final_newline=True) == "a = 1\n"


def test_imports_are_sorted_inside_a_block_only():
    dart = "import 'src/b.dart';\nimport 'package:a/a.dart' as a;\nimport 'dart:io' if (dart.library.js_interop) 'web.dart';\nexport 'src/z.dart';\nexport 'src/a.dart';\n\nimport 'c.dart'; // kept\nimport 'b.dart';\n"
    assert layout("a.dart", dart, sort_imports=True) == "import 'dart:io' if (dart.library.js_interop) 'web.dart';\nimport 'package:a/a.dart' as a;\nimport 'src/b.dart';\nexport 'src/a.dart';\nexport 'src/z.dart';\n\nimport 'c.dart'; // kept\nimport 'b.dart';\n"
    assert layout("a.cs", "using System.Text;\nusing static System.Math;\nusing System.Net;\nusing PolyGlue;", sort_imports=True) == "using System.Text;\nusing static System.Math;\nusing PolyGlue;\nusing System.Net;"
    assert layout("a.py", "import b\nimport a\n", sort_imports=True) == "import b\nimport a\n"
    # An import without names runs a module for its effects, so nothing moves across it.
    assert layout("a.mjs", 'import { c } from "./c.mjs";\nimport { b } from "./b.mjs";\nimport "./setup.mjs";\nimport { a } from "./a.mjs";\n', sort_imports=True) == 'import { b } from "./b.mjs";\nimport { c } from "./c.mjs";\nimport "./setup.mjs";\nimport { a } from "./a.mjs";\n'
    assert layout("a.swift", "@testable import Shop\npublic import Foundation\nimport struct Core.Item\n", sort_imports=True) == "import struct Core.Item\npublic import Foundation\n@testable import Shop\n"


def test_quotes_change_only_where_no_escape_has_to_change():
    text = """a = ["x", "it's", '"', "", b"y", r"\\d", \"\"\"z\"\"\"]\n"""
    assert layout("a.py", text, quotes="single") == """a = ['x', "it's", '"', '', b'y', r'\\d', \"\"\"z\"\"\"]\n"""
    assert layout("a.cpp", "char a = 'x';\n", quotes="double") == "char a = 'x';\n"


@pytest.mark.parametrize(
    ("name", "text", "message"),
    [
        ("a.cpp", 'int a;\nauto b = "open\n', "a.cpp line 2 has a text literal without an end"),
        ("a.cpp", 'auto b = R"x(open)";', "a.cpp line 1 has a text literal without an end"),
        ("a.kt", 'val a = "${open', "a.kt line 1 has a text literal without an end"),
        ("a.kt", 'val a = """open', "a.kt line 1 has a text literal without an end"),
        ("a.swift", "/* a /* b */", "a.swift line 1 has a comment without an end"),
    ],
)
def test_a_source_that_cannot_be_read_fails(name, text, message):
    with pytest.raises(SemanticError, match=message) as raised:
        layout(name, text, max_blank_lines=1)

    assert raised.value.code == "FORMATTING_SOURCE"


def test_a_target_chosen_on_the_command_line_rejects_the_option_too(tmp_path):
    (tmp_path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\nformatting: {brace_style: next_line}\ntargets: {cpp: {}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match="formatting.brace_style cannot apply to the swift target"):
        Compiler.from_file(tmp_path / "module.yaml").generate("swift", tmp_path / "out")
