import re
from pathlib import Path

import pytest
from dart_files import dart_files

from polyglue.dart_type_names import LIBRARIES, MARK
from polyglue.semantic_error import SemanticError

SUPPORT = Path(__file__).parents[1] / "support/dart/lib"


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Desk +dart { find(in: int32): int32; }", "Dart reserves the parameter name: in of Desk.find"),
        ("callback Find(is: int32): void;", "Dart reserves the parameter name: is of Find"),
        ("interface Desk +cpp { static is(value: int32): int32; }", "Dart bindings reserve the member name: is of Desk"),
        ("record Point { final: int32; }", "Dart bindings reserve the member name: final of Point"),
        ('record Point { @dart.name("int") x: int32; }', "Dart bindings reserve the member name: int of Point"),
        ('enum Kind { Idle = 0 } record Point { @dart.name("Kind") kind: Kind; }', "Dart bindings reserve the member name: Kind of Point"),
        ("record Point { props: int32; }", "Dart bindings reserve the member name: props of Point"),
        ("flags Mode { Default = 1 }", "Dart bindings reserve the member name: default of Mode"),
        ('flags Mode { @dart.name("bits") Fast = 1 }', "Dart bindings reserve the member name: bits of Mode"),
        ('enum Kind { @dart.name("index") First = 1 }', "Dart bindings reserve the member name: index of Kind"),
        ("record PolyGlue { id: int32; }", "Dart bindings reserve the type name: PolyGlue"),
        ("interface ServiceRegistry +dart { ping(): void; }", "Dart bindings reserve the type name: ServiceRegistry"),
        ("variant Date { Time: int32; Empty; }", "Dart bindings reserve the type name: DateTime"),
        ("variant Sign { On: int32; Off; } record SignOn { id: int32; }", "The Dart variant case class collides with another name: SignOn"),
        ("record Item { id: int32; } record ItemCodec { id: int32; }", "The Dart type has the name of a generated class of another type: ItemCodec"),
        ('record List { @dart.name("List") items: int32; }', "Dart bindings reserve the member name: List of List"),
        ("const FINAL: int32 = 1;", "Dart reserves the constant name: final"),
        ("interface Cart +cpp { ping(): void; } const CART_SERVICE: int32 = 1;", "Dart reserves the constant name: cartService"),
    ],
)
def test_a_name_dart_cannot_use_names_the_annotation_that_renames_it(tmp_path, source, message):
    with pytest.raises(SemanticError, match=re.escape(f"{message}. Rename it with @dart.name")) as raised:
        dart_files(tmp_path, source)

    assert raised.value.code == "DART_NAME_COLLISION"


def test_dart_name_moves_a_reserved_name_out_of_the_way(tmp_path):
    files = dart_files(tmp_path, 'interface Desk +dart { find(@dart.name("inside") in: int32): int32; }')

    assert "int find(int inside);" in files["src/desk.dart"]


# Dart accepts its built-in identifiers as the names of members and parameters.
def test_a_built_in_identifier_stays_a_member_name(tmp_path):
    desk = dart_files(tmp_path, "interface Desk +dart { get(late: int32): int32; external(): int32; }")["src/desk.dart"]

    assert "int get(int late);" in desk and "int external();" in desk


# The names that the libraries of the support export, read from the files they are declared in.
def exported(library: Path) -> set[str]:
    names = set()

    for source, shown in re.findall(r"^export '([^']+)'(?: if [^;]*?)?(?: show ([^;]+))?;", library.read_text(encoding="utf-8"), re.MULTILINE):
        names |= set(shown.split(", ")) if shown else exported(library.parent / source)

    return names | set(re.findall(r"^(?:(?:abstract|base|final|interface|sealed|mixin) )*(?:class|enum|typedef) ([A-Z]\w*)", library.read_text(encoding="utf-8"), re.MULTILINE))


def test_the_names_a_generated_file_imports_are_the_ones_the_support_has():
    libraries = {library.removeprefix("package:polyglue_support/"): names for library, names in LIBRARIES.items() if library.startswith("package:")}

    assert libraries == {library: exported(SUPPORT / library) for library in libraries}


SHARED = """
record List { ids: list<int32>; photo: bytes; }
record PolyGlueError { code: int32; }
record Method { note: string; }
enum Type { Three = 0 }
interface Object +dart { size(item: List, kinds: map<string, Type>): int32; }
interface Desk +cpp { static create(): Desk; find(id: int32): Result<List, PolyGlueError>; note(): Method; }
"""


def test_a_type_shares_its_name_with_a_type_of_dart_or_of_the_support(tmp_path):
    files = dart_files(tmp_path, SHARED)

    assert files["src/list.dart"].startswith("import 'dart:core' as polyglue;\nimport 'dart:core';\n")
    assert "final class List extends DataClass {" in files["src/list.dart"] and "final polyglue.List<int> ids;" in files["src/list.dart"]
    assert "import 'package:polyglue_support/polyglue_support.dart' hide PolyGlueError;\n" in files["src/desk.dart"] and "Result<List, PolyGlueError> find(int id);" in files["src/desk.dart"]
    assert "import 'package:polyglue_support/bridge.dart' as polyglue;\nimport 'package:polyglue_support/bridge.dart' hide ListCodec, Method;\n" in files["src/desk.dart"]
    assert "const _find = polyglue.Method(module, 'demo_desk_find'" in files["src/desk.dart"]
    assert files["demo.dart"].startswith("export 'package:polyglue_support/polyglue_support.dart' hide PolyGlueError;\n")
    assert not [name for name, code in files.items() if MARK in code]


# A name inside a comment or a text is no use of a type.
def test_a_comment_and_a_text_import_nothing(tmp_path):
    item = dart_files(tmp_path, '/// A Uint8List of a Stream.\nrecord Item { note: string = "BigInt.parse Uint8List"; }')["src/item.dart"]

    assert item.startswith("import 'package:polyglue_support/bridge.dart';\nimport 'package:polyglue_support/data_class.dart';\n\n/// A Uint8List of a Stream.\n")
