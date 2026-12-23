import re
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.dart_names import RESERVED_TYPES
from polyglue.semantic_error import SemanticError

RUNTIME = Path(__file__).parents[1] / "support/dart/runtime"
# The support libraries that generated Dart code imports without a prefix.
IMPORTED = (
    "cancellation_source",
    "cancellation_token",
    "dart_bridge",
    "field_value",
    "native_reference",
    "polyglue",
    "polyglue_binding",
    "polyglue_data",
    "polyglue_date",
    "polyglue_duration",
    "polyglue_error",
    "polyglue_error_details",
    "polyglue_exchange",
    "polyglue_inherited",
    "polyglue_status",
    "polyglue_timestamp",
    "polyglue_uuid",
    "polyglue_weak_ref",
    "provider_owner",
    "record_list_codec",
    "result",
    "void_result",
    "async_calls",
    "async_jobs",
    "stream_calls",
    "stream_producer",
)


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
        ("interface Desk +cpp { static assert(value: int32): int32; }", "Dart bindings reserve the member name: assert of Desk"),
        ("record Point { final: int32; }", "Dart bindings reserve the member name: final of Point"),
        ('record Point { @dart.name("int") x: int32; }', "Dart bindings reserve the member name: int of Point"),
        ('enum Kind { Idle = 0 } record Point { @dart.name("Kind") kind: Kind; }', "Dart bindings reserve the member name: Kind of Point"),
        ("record Point { polyglueFields: int32; }", "Dart bindings reserve the names that start with polyglue: polyglueFields of Point"),
        ("flags Mode { Object = 1 }", "Dart bindings reserve the member name: Object of Mode"),
        ('flags Mode { @dart.name("bits") Fast = 1 }', "Dart bindings reserve the member name: bits of Mode"),
        ('enum Kind { @dart.name("index") First = 1 }', "Dart bindings reserve the member name: index of Kind"),
        ("record NativeReference { id: int32; }", "Dart bindings reserve the type name: NativeReference"),
        ("interface ArgumentError +dart { ping(): void; }", "Dart bindings reserve the type name: ArgumentError"),
        ("interface Node +cpp { weaken(): void; } interface Desk +cpp { pin(node: WeakRef<Node>): void; }", "Dart bindings reserve the member name: weaken of Node"),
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


def test_every_type_the_imported_support_declares_is_reserved():
    declaration = re.compile(r"^(?:(?:abstract|base|final|interface|sealed) )*(?:class|enum|extension|typedef) ([A-Z]\w*)", re.MULTILINE)
    declared = {name for library in IMPORTED for name in declaration.findall((RUNTIME / f"{library}.dart").read_text(encoding="utf-8"))}

    # FieldValue is read through a prefix, and only a module whose records use it reserves the name.
    assert declared - RESERVED_TYPES == {"FieldValue"}
