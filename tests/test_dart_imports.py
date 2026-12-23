from pathlib import Path

import pytest

from polyglue.compiler import Compiler

SUPPORT = "import 'package:polyglue_support/{}.dart';"


def generate(root: Path, source: str) -> Path:
    config = root / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (root / "main.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("dart", root / "out")
    return root / "out/dart/lib/src"


# A generated library that uses one name in one place has no other import that could bring it in.
@pytest.mark.parametrize(
    ("source", "library", "present", "absent"),
    [
        ("interface Bank +cpp { static open(id: string): Result<int32, string>; }", "demo_bank_adapter", ["import 'dart:ffi';", SUPPORT.format("result"), SUPPORT.format("polyglue_error")], []),
        ("interface Bank +cpp { static async close(): Result<void, string>; }", "demo_bank_adapter", [SUPPORT.format("void_result"), SUPPORT.format("dart_bridge")], []),
        ("interface Bank +cpp { static totals(): list<optional<int32>>; }", "demo_bank_adapter", ["import 'dart:ffi';", SUPPORT.format("record_list_codec"), SUPPORT.format("scalar_values")], []),
        ("interface Bank +cpp { static name(): string; }", "demo_bank_adapter", [], ["import 'dart:ffi';", SUPPORT.format("polyglue_error")]),
        ("interface Feed +cpp { readings(): Stream<optional<int32>>; }", "demo_feed_adapter", [SUPPORT.format("polyglue_error")], []),
        ("interface Feed +cpp { readings(): list<string>; }", "demo_feed_adapter", [], [SUPPORT.format("polyglue_error")]),
        ("callback Undo(): void; callback History(): list<Undo>;", "demo_history_adapter", ["import 'demo_undo.dart';", "import 'demo_undo_adapter.dart';"], []),
        ("interface Node +cpp { name(): string; } interface Desk +cpp { pin(node: WeakRef<Node>): void; }", "demo_node_adapter", ["import 'service_registry.dart';", SUPPORT.format("polyglue_weak_ref")], []),
        ("interface Desk { pass(plugin: Plugin): void; } interface Plugin { name(): string; }", "demo_desk", ["import 'demo_plugin.dart';"], ["import 'demo_plugin_adapter.dart';"]),
    ],
)
def test_a_library_imports_exactly_what_its_code_names(tmp_path, source, library, present, absent):
    code = (generate(tmp_path, source) / f"{library}.dart").read_text(encoding="utf-8")

    assert [line for line in present if line not in code] == []
    assert [line for line in absent if line in code] == []


# A payload type stays promotable, so an optional list compiles, and only bytes need the copy the validation does not make.
def test_an_optional_list_case_validates_its_own_value(tmp_path):
    code = (generate(tmp_path, "variant Filter { Ids: optional<list<string>>; Raw: bytes; None; } interface Search +dart { run(filter: Filter): void; }") / "demo_filter.dart").read_text(encoding="utf-8")

    assert "FilterIds(List<String>? value) : value = value == null ? null : polyglueList.textList.snapshot(value);" in code
    assert "FilterRaw(Uint8List value) : value = snapshotResultValue(value);" in code


def test_equality_never_compares_a_field_named_other_with_itself(tmp_path):
    folder = generate(tmp_path, "record Pair { other: int32; label: string; } flags Mode { Fast = 1 } interface Desk +dart { pair(mode: Mode): Pair; }")

    assert "polyglueOther is Pair && other == polyglueOther.other && label == polyglueOther.label" in (folder / "demo_pair.dart").read_text(encoding="utf-8")
    assert "(Mode polyglueOther) => Mode._(bits | polyglueOther.bits)" in (folder / "demo_mode.dart").read_text(encoding="utf-8")
