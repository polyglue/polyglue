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
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, "interface Service {\n    header(): int32;\n}\n")).validate("c")

    assert raised.value.code == "NATIVE_NAME_COLLISION"
    assert raised.value.related == ()


@pytest.mark.parametrize(
    ("target", "source", "code"),
    [
        ("cpp", "record User { delete: int32; }", "NATIVE_NAME"),
        ("dart", "record User { late: int32; } interface Service { fetch(user: User): int32; }", "DART_NAME_COLLISION"),
        ("dart", "interface Service +cpp { release(): int32; }", "DART_NAME_COLLISION"),
        ("objc", "record User { copy: int32; } interface Service { fetch(user: User): int32; }", "OBJC_NAME_COLLISION"),
        ("kotlin", "interface Service { hashCode(): int32; }", "KOTLIN_NAME_COLLISION"),
        ("wasm", "interface Service { release(): int32; }", "WASM_NAME_COLLISION"),
    ],
)
def test_a_reserved_word_a_target_cannot_escape_is_rejected(tmp_path, target, source, code):
    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert raised.value.code == code


@pytest.mark.parametrize(("target", "file", "escaped"), [("swift", "demo.swift", "`fileprivate`"), ("swift", "demo.swift", "`self`"), ("kotlin", "kotlin/demo/User.kt", "val `fun`:")])
def test_a_reserved_word_a_target_can_escape_is_escaped(tmp_path, target, file, escaped):
    name = escaped.strip("`").removeprefix("val ").strip("`:")
    source = f"record User {{ {name}: int32; }} interface Service {{ fetch(user: User): int32; }}"

    Compiler.from_file(project(tmp_path, source)).generate(target, tmp_path / "out")

    assert escaped in (tmp_path / "out" / file).read_text(encoding="utf-8")


@pytest.mark.parametrize(
    ("source", "target", "message"),
    [
        ("interface Store {\n    async load(): int32;\n    loadComplete(): int32;\n}\n", "c", "The generated C name demo_store_load_complete of operation demo.Store.loadComplete collides with the same name of operation demo.Store.load."),
        ("record OptionalString { id: int32; }\nrecord Holder { name: optional<string>; }\n", "cpp", "The generated C name demo_optional_string of optional<string> in module demo collides with the same name of record demo.OptionalString."),
        ("interface Store { ping(): void; }\nrecord StoreAdapter { id: int32; }\n", "dart", "Two generated files share the name dart/lib/src/demo_store_adapter.dart."),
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
    (tmp_path / "domain/module.yaml").write_text("module: {name: domain}\nsources: [main.idl]\ntargets: {c: {prefix: shared, include_prefix: app/domain}}\n", encoding="utf-8")
    (tmp_path / "repository").mkdir()
    (tmp_path / "repository/main.idl").write_text("import domain.UserEntry;\nrecord Entry { owner: UserEntry; }\n", encoding="utf-8")
    (tmp_path / "repository/module.yaml").write_text("module: {name: repository}\nsources: [main.idl]\ndependencies: {domain: {path: ../domain/module.yaml}}\ntargets: {c: {prefix: shared_user}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=re.escape("The generated C name shared_user_entry of record repository.Entry collides with the same name of record domain.UserEntry.")) as raised:
        Compiler.from_file(tmp_path / "repository/module.yaml").validate("c")

    assert raised.value.span.line == 2
    assert [span.line for span in raised.value.related] == [1]


@pytest.mark.parametrize(("module", "target", "settings", "header"), [("limits", "cpp", "", "limits"), ("time", "swift", "", None), ("math", "c", "targets: {c: {include_prefix: app/math}}\n", None)])
def test_a_bundle_header_never_hides_a_standard_header(tmp_path, module, target, settings, header):
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: {module}}}\nsources: [main.idl]\n{settings}", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record Item { id: int32; }\n", encoding="utf-8")

    if header is None:
        assert Compiler.from_file(config).validate(target).module == (module,)
        return

    with pytest.raises(SemanticError, match=re.escape(f"Module {module} writes the C header {header}.h, which hides the standard header of the same name")) as raised:
        Compiler.from_file(config).validate(target)

    assert raised.value.code == "NATIVE_NAME"


def test_operations_named_like_the_cpp_glue_helpers_keep_their_own_names(tmp_path):
    source = "callback Tick(step: int32): void;\n\ninterface Store +cpp {\n    holder(): string;\n    destroy(): void;\n    watch(tick: Tick): void;\n}\n"
    Compiler.from_file(project(tmp_path, source)).generate("cpp", tmp_path / "out")
    header = (tmp_path / "out/demo.hpp").read_text(encoding="utf-8")

    assert "struct polyglue_holder_demo_store {" in header and "polyglue_destroy_demo_store(void* cookie)" in header
    assert "struct polyglue_holder_demo_tick {" in header and "polyglue_destroy_demo_tick(void* cookie)" in header
    assert "demo_store_holder(storedReference.token()" in header and "demo_store_destroy(storedReference.token()" in header
