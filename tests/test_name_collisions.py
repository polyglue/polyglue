import re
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
    config = project(tmp_path, "flags Access {\n    Bits = 1,\n}\n")
    config.write_text(config.read_text(encoding="utf-8") + "targets: {cpp: {naming: {enum_values: camelCase}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).validate("cpp")

    assert raised.value.code == "NATIVE_NAME_COLLISION" and raised.value.span.line == 2
    assert raised.value.related == ()


@pytest.mark.parametrize(("target", "source", "code"), [("cpp", "record User { delete: int32; }", "NATIVE_NAME"), ("dart", "interface Service +cpp { hashCode(): int32; }", "DART_NAME_COLLISION")])
def test_a_reserved_word_a_target_cannot_escape_is_rejected(tmp_path, target, source, code):
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert raised.value.code == code


@pytest.mark.parametrize(("target", "file", "escaped"), [("swift", "swift/User.swift", "`self`"), ("kotlin", "kotlin/demo/User.kt", "val `fun`:")])
def test_a_reserved_word_a_target_can_escape_is_escaped(tmp_path, target, file, escaped):
    name = escaped.strip("`").removeprefix("val ").strip("`:")
    source = f"record User {{ {name}: int32; }} interface Service {{ fetch(user: User): int32; }}"

    Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert escaped in (tmp_path / "out" / file).read_text(encoding="utf-8")


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Store { ping(): void; }\nrecord StoreRef { id: int32; }\n", "c", "The generated C name demo_store_ref of interface demo.Store collides with the same name of record demo.StoreRef."),
        ("interface Store { implement(): void; }\n", "cpp", "The generated C name demo_store_implement of operation demo.Store.implement collides with the same name of interface demo.Store."),
        ("callback Step(): void;\nrecord StepCall { id: int32; }\n", "cpp", "The generated C name demo_step_call of callback demo.Step collides with the same name of record demo.StepCall."),
        ("interface Store +c {\n    static open(): int32;\n    static openImplementation(): int32;\n}\n", "c", "The generated C name demo_store_open_implementation of operation demo.Store.openImplementation collides with the same name of operation demo.Store.open."),
        ("variant Reply { Text: string; }\nconst ReplyText: int32 = 1;\n", "cpp", "The generated C name DEMO_REPLY_TEXT of variant demo.Reply collides with the same name of constant demo.ReplyText."),
    ],
)
def test_generated_names_without_category_words_reject_two_owners(tmp_path, source, target, message):
    with pytest.raises(SemanticError, match=re.escape(message)) as raised:
        Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert raised.value.code == "NATIVE_NAME"
    assert not (tmp_path / "out").exists()


def test_modules_that_share_a_header_namespace_reject_the_same_c_name(tmp_path):
    (tmp_path / "domain").mkdir()
    (tmp_path / "domain/main.idl").write_text("record UserEntry { id: int32; }\n", encoding="utf-8")
    (tmp_path / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets: {c: {prefix: shared}}\n", encoding="utf-8")
    (tmp_path / "repository").mkdir()
    (tmp_path / "repository/main.idl").write_text("import domain.UserEntry;\nrecord Entry { owner: UserEntry; }\n", encoding="utf-8")
    (tmp_path / "repository/module.yaml").write_text("module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets: {c: {prefix: shared_user}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape("The generated C name shared_user_entry of record repository.Entry collides with the same name of record domain.UserEntry.")) as raised:
        Compiler.from_file(tmp_path / "repository/module.yaml").validate("c")

    assert raised.value.span.line == 2
    assert [span.line for span in raised.value.related] == [1]


# The headers of a module are in a folder with its name, so a module can have the name of a standard header.
@pytest.mark.parametrize(("module", "target"), [("limits", "cpp"), ("time", "swift"), ("math", "c"), ("limits", "python")])
def test_a_module_can_have_the_name_of_a_standard_header(tmp_path, module, target):
    config = project(tmp_path, "record Item { id: int32; }\n")
    config.write_text(f"module: {{name: {module}}}\nsources: [main.idl]\n", encoding="utf-8")

    assert Compiler.from_file(config).validate(target).module == (module,)


@pytest.mark.parametrize(("module", "target"), [("polyglue", "c"), ("polyglue.shop", "cpp"), ("sys.tools", "swift"), ("sys", "python"), ("internal", "c"), ("Internal.shop", "python")])
def test_a_module_never_shares_the_folder_of_the_headers_of_the_support_or_the_system(tmp_path, module, target):
    config = project(tmp_path, "record Item { id: int32; }\n")
    config.write_text(f"module: {{name: {module}}}\nsources: [main.idl]\ntargets: {{c: {{prefix: shop}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape(f"Module {module} writes its headers to the folder {module.split('.')[0]}, which holds other code. Rename the module.")) as raised:
        Compiler.from_file(config).validate(target)

    assert raised.value.code == "NATIVE_NAME"
