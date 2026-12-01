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


def test_dart_variants_are_sealed_classes_with_one_final_class_per_case(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/studio/module.yaml").generate("dart", tmp_path / "dart")
    variant = (tmp_path / "dart/dart/lib/src/polyglue_studio_variant_shape.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/polyglue_generated_studio.dart").read_text(encoding="utf-8")

    assert "sealed class Shape {\n    const Shape();\n}" in variant
    assert "final class ShapeCircle extends Shape {\n    const ShapeCircle(this.value);" in variant
    assert "final class ShapeEmpty extends Shape {\n    const ShapeEmpty();" in variant
    assert "    1 => ShapeLabel(values.readText(offset + 1)),\n" in variant
    assert "    3 => const ShapeEmpty(),\n" in variant
    assert "        case ShapeRatio(value: final payload):\n            words[offset] = 2;\n            words[offset + 1] = encodeFloat(payload, 64);\n" in variant
    assert "        case ShapeEmpty():\n            words[offset] = 3;\n" in variant
    assert "export 'src/polyglue_studio_variant_shape.dart' show Shape, ShapeCircle, ShapeLabel, ShapeRatio, ShapeEmpty;" in barrel
    assert "export 'package:polyglue_support/polyglue_date.dart';\nexport 'package:polyglue_support/polyglue_duration.dart';\nexport 'package:polyglue_support/polyglue_timestamp.dart';\n" in barrel


def test_dart_dates_times_and_lists_of_records_cross_as_words_and_packed_byte_values(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/studio/module.yaml").generate("dart", tmp_path / "dart")
    src = tmp_path / "dart/dart/lib/src"
    event = (src / "polyglue_studio_value_event.dart").read_text(encoding="utf-8")
    interface = (src / "polyglue_studio_interface_sorter.dart").read_text(encoding="utf-8")
    bridge = (tmp_path / "dart/polyglue-dart.cpp").read_text(encoding="utf-8")
    tags = "RecordListCodec<Tag>(2, const [0], (polyglueItem, polyglueWords, polyglueValues) { writeTag(polyglueItem, polyglueWords, 0, polyglueValues, invalid); }, (polyglueWords, polyglueValues) => readTag(polyglueWords, 0, polyglueValues))"

    assert "Event(this.day, this.at, this.took, this.shape, List<Tag> tags, List<List<Tag>> groups, List<Tag?> maybe) : tags = List<Tag>.unmodifiable(tags)" in event
    assert "import 'package:polyglue_support/polyglue_date.dart';\nimport 'package:polyglue_support/polyglue_duration.dart';\nimport 'package:polyglue_support/polyglue_timestamp.dart';\nimport 'package:polyglue_support/record_list_codec.dart';\n" in event
    assert "PolyGlueDate.decode(words[offset + 0]), PolyGlueTimestamp.decode(words[offset + 1]), PolyGlueDuration.decode(words[offset + 2])" in event
    assert "    words[offset + 0] = value.day.daysSinceEpoch;\n    words[offset + 1] = value.at.encode();\n" in event
    assert f"    values.writeRecords(offset + 6, {tags}, value.tags);\n" in event
    assert "sameResultValue(groups, other.groups)" in event
    assert "import 'package:polyglue_support/polyglue_date.dart';\n" in interface
    assert "record_list_codec" not in interface
    assert "#include <polyglue/record-list-words.hpp>" in bridge
    assert "polyglue::detail::RecordListWords::read<polyglue_studio_value_tag>(references, index, lists, invalid, 2, slots.data(), slots.size(), read, value.items, value.count);" in bridge
    assert "const auto decoded = WordBridge::readPolyglueStudioListValueTag(inputValues, 0, lists, POLYGLUE_INVALID_ARGUMENT, argument1);" in bridge
    assert "const auto encoded = WordBridge::writePolyglueStudioListValueTag(value, outputValues, 0);" in bridge
    assert "const auto decoded = WordBridge::readPolyglueStudioListValueTag(values, 0, lists, invalid, item);" in bridge


def test_dart_imports_only_the_codecs_nested_values_need(tmp_path):
    source = "record Item { count: int32; } interface Store +cpp { static create(): Store; counts(items: list<optional<int8>>): list<list<Item>>; } interface Clock +dart { now(): timestamp; }"
    Compiler.from_file(project(tmp_path / "nested", source)).generate("dart", tmp_path / "nested-dart")
    src = tmp_path / "nested-dart/dart/lib/src"
    store = (src / "polyglue_demo_interface_store_adapter.dart").read_text(encoding="utf-8")
    clock = (src / "polyglue_demo_interface_clock.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "nested-dart/dart/lib/polyglue_generated_demo.dart").read_text(encoding="utf-8")

    assert "import 'polyglue_demo_value_item.dart';\n" in store
    assert "import 'package:polyglue_support/record_list_codec.dart';\n" in store
    assert "import 'package:polyglue_support/scalar_values.dart';\n" in store
    assert "checkedInt(polyglueItem" not in store
    assert "decodeInt(polyglueWords[0 + 1], 8, true)" in store
    assert "import 'package:polyglue_support/polyglue_timestamp.dart';\n" in clock
    assert "export 'package:polyglue_support/polyglue_timestamp.dart';\n" in barrel
    assert "polyglue_date" not in barrel


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("variant Shape { Circle: int32; } record ShapeCircle { size: int32; } interface Service { run(shape: Shape): void; }", "The Dart variant case class collides with another name: ShapeCircle"),
        ("interface Listener +dart { hear(): void; } interface Hub +cpp { static create(): Hub; listen(listeners: list<Listener>): void; }", "Dart lists of interface references, or of values that hold them, are not implemented"),
    ],
)
def test_dart_rejects_colliding_variant_cases_and_lists_of_references(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        Compiler.from_file(project(tmp_path / "rejected", source)).generate("dart", tmp_path / "rejected-dart")
