import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.dart_type_names import EXTENSIONS, MARK, SUPPORT_LIBRARIES
from polyglue.semantic_error import SemanticError

RUNTIME = Path(__file__).parents[1] / "support/dart/runtime"


def generate(root: Path, source: str) -> Path:
    config = root / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("dart", root / "out")
    return root / "out/dart/lib/src"


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Desk +dart { find(in: int32): int32; }", "Dart reserves the parameter name: in of Desk.find"),
        ("callback Find(is: int32): void;", "Dart reserves the parameter name: is of Find"),
        ("interface Desk +cpp { static is(value: int32): int32; }", "Dart bindings reserve the member name: is of Desk"),
        ("record Point { final: int32; }", "Dart bindings reserve the member name: final of Point"),
        ('record Point { @dart.name("int") x: int32; }', "Dart bindings reserve the member name: int of Point"),
        ('enum Kind { Idle = 0 } record Point { @dart.name("Kind") kind: Kind; }', "Dart bindings reserve the member name: Kind of Point"),
        ("record Point { polyglueFields: int32; }", "Dart bindings reserve the names that start with polyglue: polyglueFields of Point"),
        ("flags Mode { Default = 1 }", "Dart bindings reserve the member name: default of Mode"),
        ('flags Mode { @dart.name("bits") Fast = 1 }', "Dart bindings reserve the member name: bits of Mode"),
        ('enum Kind { @dart.name("index") First = 1 }', "Dart bindings reserve the member name: index of Kind"),
        ("record PolyGlue { id: int32; }", "Dart bindings reserve the type name: PolyGlue"),
        ("interface ServiceRegistry +dart { ping(): void; }", "Dart bindings reserve the type name: ServiceRegistry"),
        ("variant Dart { Start: int32; Empty; }", "Dart bindings reserve the type name: DartStart"),
        ('record List { @dart.name("List") items: int32; }', "Dart bindings reserve the member name: List of List"),
        ('@dart.name("polyglueTypeList") record Items { id: int32; }', "Dart bindings reserve the names that start with polyglue: polyglueTypeList"),
        ("interface Node +dart { weaken(): void; }", "Dart bindings reserve the member name: weaken of Node"),
        ("const FINAL: int32 = 1;", "Dart reserves the constant name: final"),
    ],
)
def test_a_name_dart_cannot_use_names_the_annotation_that_renames_it(tmp_path, source, message):
    with pytest.raises(SemanticError, match=re.escape(f"{message}. Rename it with @dart.name")) as raised:
        generate(tmp_path, source)

    assert raised.value.code == "DART_NAME_COLLISION"


def test_dart_name_moves_a_reserved_name_out_of_the_way(tmp_path):
    code = (generate(tmp_path, 'interface Desk +dart { find(@dart.name("inside") in: int32): int32; }') / "demo_desk.dart").read_text(encoding="utf-8")

    assert "int find(int inside);" in code


# Dart accepts its built-in identifiers as the names of members and parameters.
def test_a_built_in_identifier_stays_a_member_name(tmp_path):
    code = (generate(tmp_path, "interface Desk +dart { get(late: int32): int32; external(): int32; }") / "demo_desk.dart").read_text(encoding="utf-8")

    assert "int get(int late);" in code and "int external();" in code


# The public names a support library brings, with those of its parts and of the libraries it exports.
def library_names(library: str) -> set[str]:
    text = (RUNTIME / f"{library}.dart").read_text(encoding="utf-8")
    declared = re.findall(r"^(?:(?:abstract|base|final|interface|sealed) )*(?:class|enum|extension|typedef) ([A-Z]\w*)", text, re.MULTILINE)
    functions = re.findall(r"^[A-Za-z][\w<>?, ]* ([a-z]\w*)(?:<[^(]*>)?\(", text, re.MULTILINE)
    return {*declared, *functions, *(name for source in re.findall(r"^(?:part|export) '(\w+)\.dart'", text, re.MULTILINE) for name in library_names(source))}


def test_the_names_of_every_support_library_match_its_source():
    assert {library: library_names(library) for library in SUPPORT_LIBRARIES} == SUPPORT_LIBRARIES


def test_the_methods_of_every_support_extension_match_its_source():
    sources = {name: text for path in RUNTIME.glob("*.dart") for text in [path.read_text(encoding="utf-8")] for name in re.findall(r"^extension (\w+)", text, re.MULTILINE)}
    methods = {name: set(re.findall(r"^  [A-Za-z][\w<>?, ]* ([a-z]\w*)(?:<[^(]*>)?\(", text[text.index(f"extension {name}") :].split("\n}\n")[0], re.MULTILINE)) for name, text in sources.items()}

    assert {name: names for name, names in methods.items() if names} == EXTENSIONS


SHARED = """
record List { ids: list<int32>; photo: bytes; }
record PolyGlueError { code: int32; }
record NativeReference { note: string; }
enum DartStreams { One = 0 }
enum Pointer { Two = 0 }
enum Type { Three = 0 }
interface Object +dart { size(item: List, kinds: map<string, Type>): int32; }
interface Desk +cpp { static create(): Desk; find(id: int32): Result<List, PolyGlueError>; crowd(): Stream<int32>; }
"""


def test_a_type_shares_its_name_with_a_type_of_dart_or_of_the_support_package(tmp_path):
    source = generate(tmp_path, SHARED)
    record = (source / "demo_list.dart").read_text(encoding="utf-8")
    desk = (source / "demo_desk_adapter.dart").read_text(encoding="utf-8")
    entry = (source.parent / "demo.dart").read_text(encoding="utf-8")

    assert "final class List {" in record and "final polyglueNames.List<int> ids;" in record
    assert "import 'dart:core';\nimport 'dart:core' as polyglueNames;\n" in record
    assert "Result<List, PolyGlueError> find(int id)" in desk
    assert "import 'package:polyglue_support/dart_bridge.dart' hide DartStreams, NativeReference;\nimport 'package:polyglue_support/dart_bridge.dart' as polyglueNames;\n" in desk
    assert "import 'dart:ffi';\nimport 'dart:ffi' as polyglueNames;\n" in desk and "polyglueNames.Pointer<" in desk
    assert "export 'package:polyglue_support/polyglue_error.dart' hide PolyGlueError;\n" in entry and "export 'package:polyglue_support/result.dart';\n" in entry
    assert not [path for path in tmp_path.rglob("*.dart") if MARK in path.read_text(encoding="utf-8")]


# The module takes the only name of the library, so its entry exports nothing of it, and the name inside a comment or a text stays as it is.
def test_a_library_whose_every_name_is_taken_is_not_exported(tmp_path):
    source = generate(tmp_path, '/// A Result of its own.\n@dart.name("Result") record Outcome { code: int32 = 1; }')
    entry = (source.parent / "demo.dart").read_text(encoding="utf-8")

    assert "polyglue_support/result.dart" not in entry and "export 'src/demo_outcome.dart' show Result;" in entry
    assert "/// A Result of its own.\n" in (source / "demo_outcome.dart").read_text(encoding="utf-8")


def test_the_web_files_read_the_types_of_dart_through_the_prefix(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\ntargets: {dart: {web: true}, wasm: {}}\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text("record List { ids: list<int32>; }", encoding="utf-8")
    Compiler.from_file(config).generate("dart", tmp_path / "out")

    assert "final polyglueNames.List<int> ids;" in (tmp_path / "out/dart/lib/src/web/demo_list.dart").read_text(encoding="utf-8")


def test_a_module_without_shared_names_reads_dart_directly(tmp_path):
    generate(tmp_path, "record Point { ids: list<int32>; }")

    assert not [path for path in (tmp_path / "out/dart").rglob("*.dart") if "polyglueNames" in path.read_text(encoding="utf-8")]
