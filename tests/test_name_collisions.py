from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def project(root: Path, source: str) -> Path:
    config = root / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    return config


@pytest.mark.parametrize(
    ("source", "target", "first_line", "second_line"),
    [
        ("record User {\n    userId: int32;\n    user_id: int32;\n}\n", "c", 2, 3),
        ('record First { id: int32; }\n@c.name("first")\nrecord Second { id: int32; }\n', "c", 1, 2),
        ("enum Mode {\n    Ready = 1,\n    READY = 2,\n}\n", "cpp", 2, 3),
        ("interface Service {\n    find(data: bytes): int32;\n    find(data: list<uint8>): int32;\n}\n", "cpp", 2, 3),
        ("interface Service {\n    getUserID(): int32;\n    getUserId(): int32;\n}\n", "cpp", 2, 3),
    ],
)
def test_a_collision_between_two_declarations_reports_both(tmp_path, source, target, first_line, second_line):
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, source)).validate(target)

    assert raised.value.code == "NATIVE_NAME_COLLISION"
    assert raised.value.span.line == second_line
    assert [span.line for span in raised.value.related] == [first_line]


def test_a_name_the_generator_keeps_reports_only_the_declaration(tmp_path):
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, "interface Service {\n    header(): int32;\n}\n")).validate("c")

    assert raised.value.code == "NATIVE_NAME_COLLISION"
    assert raised.value.related == ()


@pytest.mark.parametrize(
    ("target", "source", "code"),
    [
        ("cpp", "record User { delete: int32; }", "NATIVE_NAME"),
        ("dart", "record User { late: int32; } interface Service { fetch(user: User): int32; }", "DART_NAME_COLLISION"),
        ("objc", "record User { copy: int32; } interface Service { fetch(user: User): int32; }", "OBJC_NAME_COLLISION"),
        ("kotlin", "interface Service { hashCode(): int32; }", "KOTLIN_NAME_COLLISION"),
        ("wasm", "interface Service { close(): int32; }", "WASM_NAME_COLLISION"),
    ],
)
def test_a_reserved_word_a_target_cannot_escape_is_rejected(tmp_path, target, source, code):
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert raised.value.code == code


@pytest.mark.parametrize(("target", "file", "escaped"), [("swift", "polyglue-native.swift", "`fileprivate`"), ("swift", "polyglue-native.swift", "`self`"), ("kotlin", "kotlin/polyglue/generated/demo/User.kt", "val `fun`:")])
def test_a_reserved_word_a_target_can_escape_is_escaped(tmp_path, target, file, escaped):
    name = escaped.strip("`").removeprefix("val ").strip("`:")
    source = f"record User {{ {name}: int32; }} interface Service {{ fetch(user: User): int32; }}"

    Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert escaped in (tmp_path / "out" / file).read_text(encoding="utf-8")
