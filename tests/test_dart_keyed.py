from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


def project(path: Path, source: str) -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    return config


def test_dart_sets_and_maps_cross_as_packed_keys_and_entries_and_reject_repeated_keys(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/keyed/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    shelf = (src / "polyglue_keyed_value_shelf.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")
    names = "RecordListCodec<String>(1, const [0], (polyglueItem, polyglueWords, polyglueValues) { polyglueValues.writeText(0, polyglueItem, invalid); }, (polyglueWords, polyglueValues) => polyglueValues.readText(0))"

    assert "Shelf(Set<String> names, Map<String, int> counts, Set<BigInt> ids, Set<Color> colors, Map<int, Sample> samples, Map<String, Set<BigInt>> groups, List<Sample> history) : names = Set<String>.unmodifiable(names), counts = Map<String, int>.unmodifiable(counts)" in shelf
    assert f"    values.writeRecords(offset + 0, {names}, value.names.toList());\n" in shelf
    assert "value.counts.entries.toList());\n" in shelf
    assert "return Shelf(distinctSet(values.readRecords(offset + 0, " in shelf
    assert "distinctMap(values.readRecords(offset + 4, RecordListCodec<MapEntry<int, Sample>>(4, const [1, 2, 3], " in shelf
    assert "writeSample(polyglueItem.value, polyglueWords, 1, polyglueValues, invalid);" in shelf
    assert "sameResultValue(groups, other.groups)" in shelf and "resultValueHash(colors)" in shelf
    assert "polyglue::detail::RecordListWords::read<polyglue_bytes_view>(references, index, lists, invalid, 1, slots.data(), slots.size(), read, value.items, value.count);" in bridge
    assert "polyglue::detail::RecordListWords::read<polyglue_keyed_map_6_string_int32_entry>(references, index, lists, invalid, 2, slots.data(), slots.size(), read, value.items, value.count);" in bridge
    assert "const auto decoded = WordBridge::readPolyglueKeyedSetUint64(references, offset + 2, lists, invalid, value.ids);" in bridge


def test_dart_overloads_need_a_distinct_dart_name_on_each_operation(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/keyed/module.yaml").generate("dart", tmp_path / "dart")
    adapter = (tmp_path / "dart/dart/lib/src/polyglue_keyed_interface_keeper_adapter.dart").read_text(encoding="utf-8")

    assert "String findById(int _arg1) {" in adapter
    assert "'polyglue_dart_invoke_polyglue_keyed_call_keeper_find_int32'" in adapter
    assert "int findByName(String _arg1) {" in adapter
    assert "'polyglue_dart_invoke_polyglue_keyed_call_keeper_find_string'" in adapter

    unnamed = "interface Store { find(id: int32): int32; find(name: string): int32; }"
    with pytest.raises(SemanticError, match="Overloaded operation find needs @dart.name on every overload"):
        Compiler.from_file(project(tmp_path / "unnamed", unnamed)).generate("dart", tmp_path / "unnamed-dart")

    repeated = 'interface Store { @dart.name("find") find(id: int32): int32; @dart.name("find") find(name: string): int32; }'
    with pytest.raises(SemanticError, match="Native identifier collision: find") as error:
        Compiler.from_file(project(tmp_path / "repeated", repeated)).generate("dart", tmp_path / "repeated-dart")
    assert error.value.code == "NATIVE_NAME_COLLISION"


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("interface Listener +dart { run(): void; } record Board { listeners: map<string, Listener>; } interface Store +cpp { static create(): Store; show(board: Board): void; }", "Dart map values with interface references are not implemented"),
        ("record Map { size: int32; }", "Dart bindings reserve the type name: Map"),
        ("record Set { size: int32; }", "Dart bindings reserve the type name: Set"),
    ],
)
def test_dart_rejects_map_values_with_references_and_core_collection_names(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path / "demo", source)).generate("dart", tmp_path / "dart")


def test_dart_releases_names_the_generated_code_never_references(tmp_path):
    source = "record Never { size: int32; } record PolyGlueToken { size: int32; } interface Store +cpp { static create(): Store; echo(value: Never): PolyGlueToken; }"
    Compiler.from_file(project(tmp_path / "names", source)).generate("dart", tmp_path / "names-dart")
    adapter = (tmp_path / "names-dart/dart/lib/src/polyglue_demo_interface_store_adapter.dart").read_text(encoding="utf-8")

    assert "PolyGlueToken echo(Never _arg1) {" in adapter
