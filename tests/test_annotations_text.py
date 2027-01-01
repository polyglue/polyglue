from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.native_note import NativeNote
from polyglue.note_renderer import NoteRenderer
from polyglue.semantic_error import SemanticError

NOTES = """
/// A person.
/// Ends a block */ safely.
@deprecated("Use Member")
record Person {
    /// The display name.
    name: string;
    age: int32;
}

/// Ways to sort.
@deprecated("Use Order")
enum Sort {
    /// By name.
    Name = 0,
    Age = 1,
}

flags Access {
    /// Reading.
    Read = 1,
}

/// One of two shapes.
variant Shape {
    /// A circle.
    Circle: float64;
    Empty;
}

/// Finds people.
interface Directory {
    /// Looks a person up.
    find(name: string): Person;
}

/// Reports progress.
@deprecated("Use Watcher")
callback Progress(done: int32): void;

/// The largest page.
@deprecated("Use Limits")
const MaxPage: int32 = 100;
"""

SIMPLE = "record Item { label: string; }\n"


def project(root: Path, source: str, settings: str = "") -> Compiler:
    root.mkdir(parents=True, exist_ok=True)
    config = root / "module.yaml"
    config.write_text(f"module: {{name: notes}}\nsources: [notes.idl]\n{settings}", encoding="utf-8")
    (root / "notes.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def generated(root: Path, target: str, source: str, settings: str = "") -> dict[str, str]:
    output = root / target
    names = project(root, source, settings).generate(target, output)
    return {name: (output / name).read_text(encoding="utf-8") for name in names if (output / name).is_file()}


def text(files: dict[str, str]) -> str:
    return "\n".join(files.values())


def test_c_and_cpp_copy_documentation_and_mark_deprecation(tmp_path):
    files = generated(tmp_path / "cpp", "c", NOTES)
    person = files["cpp/notes/Person.hpp"]

    assert '/// A person.\n/// Ends a block */ safely.\nstruct [[deprecated("Use Member")]] Person {\n    /// The display name.\n    std::string name;' in person
    # The generated code names a deprecated declaration without a warning of its own.
    assert person.index("#include <polyglue/deprecated-begin.hpp>") < person.index("struct") < person.index("#include <polyglue/deprecated-end.hpp>")
    assert all("#include <polyglue/deprecated-begin.hpp>" in contents for name, contents in files.items() if name.endswith((".hpp", ".cpp")))
    assert '/// Ways to sort.\nenum class [[deprecated("Use Order")]] Sort : std::int32_t {\n    /// By name.\n' in files["cpp/notes/Sort.hpp"]
    assert "    /// Reading.\n    static const Access Read;" in files["cpp/notes/Access.hpp"] and "    /// A circle.\n    struct Circle {" in files["cpp/notes/Shape.hpp"]
    assert '/// Reports progress.\nusing Progress [[deprecated("Use Watcher")]] = std::function<' in files["cpp/notes/Progress.hpp"]
    assert '[[deprecated("Use Limits")]] inline constexpr std::int32_t MAX_PAGE = 100;' in files["cpp/notes/Constants.hpp"]
    assert "    /// Looks a person up.\n    virtual Person find(" in files["cpp/notes/Directory.hpp"]

    # C has no attribute that every compiler knows, so the comment says it.
    assert "/// A person.\n/// Ends a block */ safely.\n/// @deprecated Use Member\ntypedef struct notes_person {\n    /// The display name.\n" in files["c/notes/person.h"]
    assert "/// A circle.\n#define NOTES_SHAPE_CIRCLE 0u /* double */" in files["c/notes/shape.h"] and "/// Looks a person up.\npolyglue_status notes_directory_find(" in files["c/notes/directory.h"]
    assert not any("deprecated(" in contents for name, contents in files.items() if name.endswith(".h"))


def test_each_managed_target_copies_documentation_and_marks_deprecation(tmp_path):
    swift = text(generated(tmp_path / "swift", "swift", NOTES))
    assert '/// A person.\n/// Ends a block */ safely.\n@available(*, deprecated, message: "Use Member")\npublic struct Person' in swift
    assert "    /// By name.\n    case name = 0" in swift
    assert "    /// A circle.\n    case circle(" in swift
    assert '@available(*, deprecated, message: "Use Limits")\npublic let maxPage' in swift

    kotlin = text(generated(tmp_path / "kotlin", "kotlin", NOTES))
    assert '/**\n * A person.\n * Ends a block *\\/ safely.\n */\n@Deprecated("Use Member")\ndata class Person(' in kotlin
    assert '@file:Suppress("DEPRECATION")' in kotlin
    assert "        /** Reading. */\n        val READ:" in kotlin

    dart = text(generated(tmp_path / "dart", "dart", NOTES))
    assert "/// A person.\n/// Ends a block */ safely.\n@Deprecated('Use Member')\nfinal class Person extends DataClass {" in dart

    objc = text(generated(tmp_path / "objc", "objc", NOTES))
    assert "/// A person.\n/// Ends a block */ safely.\n/// @deprecated Use Member\nNS_SWIFT_NAME(Person)" in objc

    wasm = generated(tmp_path / "wasm", "wasm", NOTES)
    types = next(contents for name, contents in wasm.items() if name.endswith(".d.mts"))
    assert "/**\n * A person.\n * Ends a block *\\/ safely.\n * @deprecated Use Member\n */\nexport class Person extends DataClass {" in types
    assert "    /** Looks a person up. */\n    find(name: string): Person;" in types


def test_target_name_annotations_rename_each_managed_target(tmp_path):
    source = """
@kotlin.name("KotlinItem") @dart.name("DartItem") @javascript.name("JsItem") @typescript.name("JsItem") @objc.name("ObjcItem") @swift.name("SwiftItem")
record Item {
    @kotlin.name("kotlinLabel") @swift.name("swiftLabel") label: string;
}

interface Store {
    @kotlin.name("kotlinFind") @dart.name("dartFind") @objc.name("objcFind") @javascript.name("jsFind")
    find(id: int32): Item;
}
"""
    kotlin = text(generated(tmp_path / "k", "kotlin", source))
    assert "data class KotlinItem(" in kotlin and "fun kotlinFind(" in kotlin
    assert "final class DartItem extends DataClass {" in text(generated(tmp_path / "d", "dart", source))
    swift = text(generated(tmp_path / "s", "swift", source))
    assert "public struct SwiftItem" in swift and "public var swiftLabel: String" in swift
    objc = text(generated(tmp_path / "o", "objc", source))
    assert "@interface NotesObjcItem : NSObject" in objc and "objcFind:" in objc
    types = text(generated(tmp_path / "w", "wasm", source))
    assert "export class JsItem extends DataClass {" in types and "jsFind(id: number): JsItem;" in types


def test_javascript_and_typescript_names_must_agree(tmp_path):
    with pytest.raises(SemanticError, match="@javascript.name and @typescript.name disagree: A and B"):
        project(tmp_path, '@javascript.name("A") @typescript.name("B") record Item { label: string; }').validate("wasm")


def test_swift_names_labels_and_the_label_policy_shape_calls(tmp_path):
    source = """
interface Finder {
    @swift.name("index(of:in:)") locate(value: int32, items: string): int32;
    move(@swift.label("_") from: int32, @swift.label("to") target: int32): void;
    @swift.name("shift(by:)") shift(@swift.label("by") amount: int32): void;
    add(left: int32, right: int32): int32;
}
"""
    swift = text(generated(tmp_path / "a", "swift", source))
    assert "func index(of: Int32, in: String) throws -> Int32" in swift
    assert "func move(_: Int32, to: Int32) throws" in swift
    assert "func add(left: Int32, right: Int32) throws -> Int32" in swift
    assert "func shift(by: Int32) throws" in swift
    first = text(generated(tmp_path / "b", "swift", source, "targets:\n  swift: {argument_labels: {policy: omit_first}}\n"))
    assert "func add(_: Int32, right: Int32) throws -> Int32" in first
    every = text(generated(tmp_path / "c", "swift", source, "targets:\n  swift: {argument_labels: {policy: omit_all}}\n"))
    assert "func add(_: Int32, _: Int32) throws -> Int32" in every
    assert "func move(_: Int32, to: Int32) throws" in every


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ('interface Finder { @swift.name("index(of:)") locate(value: int32, items: string): int32; }', "@swift.name gives 1 argument labels, but locate has 2 parameters"),
        ('interface Finder { @swift.name("index(of:)") locate(@swift.label("x") value: int32): int32; }', "@swift.label x disagrees with the label of that @swift.name gives locate"),
        ('interface Finder { @swift.name("index(") locate(value: int32): int32; }', "@swift.name must be a Swift name such as index"),
        ('interface Finder { locate(@swift.label("2x") value: int32): int32; }', "@swift.label must be a Swift argument label"),
    ],
)
def test_invalid_swift_names_fail(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message) as raised:
        project(tmp_path, source).validate("swift")

    assert raised.value.code == "SWIFT_NAME"


def test_swift_label_policy_must_be_known(tmp_path):
    with pytest.raises(SemanticError, match="targets.swift.argument_labels.policy must be one of"):
        project(tmp_path, SIMPLE, "targets:\n  swift: {argument_labels: {policy: sometimes}}\n").validate("swift")


def test_objective_c_selectors_replace_every_keyword_and_check_their_count(tmp_path):
    source = 'interface Clock { @objc.selector("tickWithCount:error:") tick(count: int32): void; @objc.selector("waitWithCompletion:") async wait(): void; }'
    objc = text(generated(tmp_path / "ok", "objc", source))
    assert "- (BOOL)tickWithCount:(int32_t)count error:(NSError **)error" in objc
    assert "- (void)waitWithCompletion:(void (^)(NSError *_Nullable error))completion" in objc

    with pytest.raises(SemanticError, match="must have 2 keywords") as raised:
        project(tmp_path / "bad", 'interface Clock { @objc.selector("tick:") tick(count: int32): void; }').validate("objc")

    assert raised.value.code == "OBJC_SELECTOR"


def test_module_naming_applies_to_every_target_and_a_target_overrides_it(tmp_path):
    source = "record user_card { label: string; }\ninterface Store { find_user(id: int32): user_card; }\n"
    settings = "naming:\n  types: {suffix: Model}\ntargets:\n  kotlin:\n    naming:\n      types: {prefix: K}\n      methods: snake_case\n"
    kotlin = generated(tmp_path / "k", "kotlin", source, settings)
    joined = text(kotlin)
    assert "data class KUserCardModel(" in joined and "fun find_user(" in joined
    assert "_KStore_1Binding_native" not in joined
    swift = text(generated(tmp_path / "s", "swift", source, settings))
    assert "public struct UserCardModel" in swift and "func findUser(" in swift
    header = text(generated(tmp_path / "c", "c", source, settings))
    assert "notes_user_card" in header


def test_jni_symbols_escape_underscores_of_renamed_bindings(tmp_path):
    source = "interface StoreFront { find(id: int32): int32; }\n"
    kotlin = text(generated(tmp_path, "kotlin", source, "targets:\n  kotlin:\n    naming:\n      interfaces: snake_case\n"))
    assert "class store_frontProxy" in kotlin
    assert "Java_notes_store_1frontProxy_find(" in kotlin


def test_typescript_parameters_cannot_use_reserved_words(tmp_path):
    with pytest.raises(SemanticError, match="JavaScript cannot name a parameter with the reserved word: function") as raised:
        project(tmp_path, "interface Store { save(function: int32): void; }").validate("wasm")

    assert raised.value.code == "WASM_NAME_COLLISION"


def test_generated_sources_start_with_the_configured_header(tmp_path):
    plain = generated(tmp_path / "plain", "cpp", SIMPLE)
    assert plain["cpp/notes/Item.hpp"].startswith("// Generated from the notes module. Do not edit this file, edit the IDL and generate again.\n\n")

    settings = 'file_header: {copyright: "Copyright (c) 2026 Example", license: MIT, include_generator_version: true, include_source_path: true}\ntargets:\n  cpp: {file_header: {generated_warning: false}}\n'
    custom = generated(tmp_path / "custom", "cpp", SIMPLE, settings)["cpp/notes/Item.hpp"]
    assert custom.startswith("// Generator: PolyGlue ")
    assert "// Sources: notes.idl\n// Copyright (c) 2026 Example\n// SPDX-License-Identifier: MIT\n\n" in custom
    assert "Generated by PolyGlue" not in custom

    dart = generated(tmp_path / "dart", "dart", SIMPLE)
    assert next(contents for name, contents in dart.items() if name.endswith("pubspec.yaml")).startswith("# Generated from the notes module")


@pytest.mark.parametrize(("settings", "message"), [("file_header: {license: ''}\n", "file_header.license must be one nonempty line"), ("targets:\n  cpp: {file_header: {generated_warning: maybe}}\n", "targets.cpp.file_header.generated_warning must be true or false")])
def test_invalid_header_settings_fail(tmp_path, settings, message):
    with pytest.raises(SemanticError, match=message):
        project(tmp_path, SIMPLE, settings).validate("cpp")


def test_a_deprecation_without_documentation_renders_only_where_a_target_has_an_attribute():
    notes = {"notes_item": NativeNote((), "Use Other")}
    assert NoteRenderer(notes, "cpp").doc("notes_item") == ""
    assert NoteRenderer(notes, "cpp").deprecated("notes_item") == '[[deprecated("Use Other")]] '
    assert NoteRenderer(notes, "objc").deprecated("notes_item") == ""
    assert NoteRenderer(notes, "objc").doc("notes_item") == "/// @deprecated Use Other\n"
