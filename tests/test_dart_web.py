from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples"


# Declarations Dart Web does not carry yet, with the name its diagnostic uses.
def project(path: Path, source: str, settings: str = "{package: demo_web, web: true}", extra: str = "") -> Path:
    path.mkdir()
    (path / "demo.idl").write_text(source, encoding="utf-8")
    config = path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{extra}targets:\n  cpp: {{namespace: demo}}\n  dart: {settings}\n", encoding="utf-8")
    return config


def test_the_package_entry_picks_the_web_files_through_conditional_exports(tmp_path):
    Compiler.from_file(EXAMPLES / "dart/web/module.yaml").generate("dart", tmp_path / "dart")
    lib = tmp_path / "dart/dart/lib"
    barrel = (lib / "journal.dart").read_text(encoding="utf-8")
    record = (lib / "src/web/journal_entry.dart").read_text(encoding="utf-8")
    journal = (lib / "src/web/journal_journal.dart").read_text(encoding="utf-8")
    reader = (lib / "src/web/journal_reader.dart").read_text(encoding="utf-8")
    bindings = (lib / "src/web/service_registry.dart").read_text(encoding="utf-8")

    assert "export 'src/service_registry.dart' if (dart.library.js_interop) 'src/web/service_registry.dart' show ServiceRegistry;" in barrel
    assert "export 'package:polyglue_support/polyglue.dart' if (dart.library.js_interop) 'package:polyglue_support/web_polyglue.dart';" in barrel
    assert "export 'package:polyglue_support/dart_attachment.dart' if (dart.library.js_interop) 'package:polyglue_support/web_platform.dart';" in barrel
    assert "export 'src/journal_entry.dart' if (dart.library.js_interop) 'src/web/journal_entry.dart' show Entry;" in barrel
    assert "export 'src/journal_tone.dart';" in barrel
    assert "dart:ffi" not in record + journal + reader + bindings
    assert "import '../journal_tone.dart';" in record
    assert "bridge.construct('Entry', [value.title.toJS, bridge.bigint(value.count), bridge.bigint(value.total), value.ratio.toJS, value.data.toJS, value.tone.rawValue.toJS, value.marks.bits.toJS, bridge.options({ 'note': switch (value.note) { final present1? => present1.toJS, null => null } })]);" in record
    assert "note: switch (bridge.field(value, 'note')) { final present1? => (present1 as JSString).toDart, null => null }" in record
    assert "static Journal create(String owner) => polyglueWebStaticJournalCreate(owner);" in journal
    assert "return switch (result) { final present1? => polyglueWebReadEntry(bridge, present1 as JSObject), null => null };" in journal
    assert "'heard': ((JSAny? polyglueArgument1) {" in reader
    assert "bridge.fail(error);" in reader
    assert "WebBridge get polyglueModuleBridge => PolyGlue.bridge('journal');" in bindings
    assert "bridge.setService('Clock', polyglueWebLendClock(bridge, implementation as Clock));" in bindings
    assert "if (T == Archive) {\n            return polyglueWebAdoptArchive(bridge, reference);" in bindings
    assert "Journal polyglueWebStaticJournalCreate(String polyglueArgument1) {\n    final bridge = polyglueModuleBridge;\n    final result = bridge.call(bridge.token('Journal'), 'create', [polyglueArgument1.toJS]);" in journal


def test_a_native_only_package_exports_only_its_native_files(tmp_path):
    config = project(tmp_path / "module", "record Point { x: int32; }\n", "{package: demo_native}")
    Compiler.from_file(config).generate("dart", tmp_path / "dart")
    barrel = (tmp_path / "dart/dart/lib/demo_native.dart").read_text(encoding="utf-8")

    assert "js_interop" not in barrel
    assert not (tmp_path / "dart/dart/lib/src/web").exists()


def test_web_values_convert_every_scalar_through_its_exact_javascript_form(tmp_path):
    source = "const Limit: int32 = 3;\nrecord Sample { flag: bool; small: int16; wide: uint64; }\ninterface Probe +cpp { static make(): Probe; echo(sample: Sample, flag: bool, ratio: float32, wide: optional<int64>): Sample; }\ninterface Lamp +dart +js { lit(level: int32): bool; }\ninterface Checks +cpp { static reset(): void; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    web = tmp_path / "dart/dart/lib/src/web"
    record = (web / "demo_sample.dart").read_text(encoding="utf-8")
    probe = (web / "demo_probe.dart").read_text(encoding="utf-8")
    lamp = (web / "demo_lamp.dart").read_text(encoding="utf-8")
    checks = (web / "demo_checks.dart").read_text(encoding="utf-8")

    assert "Sample((bridge.field(value, 'flag') as JSBoolean).toDart, (bridge.field(value, 'small') as JSNumber).toDartInt, bridge.dartBigInt(bridge.field(value, 'wide')))" in record
    assert "import 'package:polyglue_support/scalar_values.dart';" in record
    assert "[polyglueWebWriteSample(bridge, polyglueArgument1), polyglueArgument2.toJS, polyglueArgument3.toJS, switch (polyglueArgument4) { final present1? => bridge.bigint(present1), null => null }]" in probe
    assert "final result = value.lit((polyglueArgument1 as JSNumber).toDartInt);\n                return result.toJS;" in lamp
    assert "import 'dart:js_interop';" not in checks
    assert "export 'src/constants.dart';" in (tmp_path / "dart/dart/lib/demo_web.dart").read_text(encoding="utf-8")


def test_web_collections_cross_as_javascript_arrays_typed_arrays_sets_and_maps(tmp_path):
    source = "record Tag { name: string; }\ninterface Shelf +cpp { static make(): Shelf; sort(tags: list<Tag>, sizes: array<int32>, open: array<bool>, ids: array<int64>, groups: list<list<int32>>, notes: list<optional<string>>): array<uint64>; weights(): array<float32>; switches(): array<bool>; tags(): list<Tag>; names(): set<string>; index(names: set<string>, counts: map<string, int64>): map<int32, list<Tag>>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    shelf = (tmp_path / "dart/dart/lib/src/web/demo_shelf.dart").read_text(encoding="utf-8")

    assert "import 'dart:typed_data';" in shelf
    assert "import 'demo_tag.dart';" in shelf
    assert (
        "[<JSAny?>[for (final item1 in polyglueArgument1) polyglueWebWriteTag(bridge, item1)].toJS, polyglueArgument2.toJS, Uint8List.fromList([for (final flag1 in polyglueArgument3) flag1 ? 1 : 0]).toJS, bridge.bigints(polyglueArgument4, true), <JSAny?>[for (final item1 in polyglueArgument5) <JSAny?>[for (final item2 in item1) item2.toJS].toJS].toJS, <JSAny?>[for (final item1 in polyglueArgument6) switch (item1) { final present2? => present2.toJS, null => null }].toJS]"
        in shelf
    )
    assert "return bridge.dartBigInts(result);" in shelf
    assert "return Float32List.fromList((result as JSFloat32Array).toDart);" in shelf
    assert "return [for (final flag1 in (result as JSUint8Array).toDart) flag1 != 0];" in shelf
    assert "return [for (final item1 in (result as JSArray<JSAny?>).toDart) polyglueWebReadTag(bridge, item1 as JSObject)];" in shelf
    assert "{for (final item1 in bridge.items(result)) (item1 as JSString).toDart}" in shelf
    assert "[bridge.set(<JSAny?>[for (final item1 in polyglueArgument1) item1.toJS].toJS), bridge.map(<JSAny?>[for (final entry1 in polyglueArgument2.entries) ...[entry1.key.toJS, bridge.bigint(entry1.value)]].toJS)]" in shelf
    assert "return {for (final (key1, value1) in bridge.entries(result)) (key1 as JSNumber).toDartInt: [for (final item2 in (value1 as JSArray<JSAny?>).toDart) polyglueWebReadTag(bridge, item2 as JSObject)]};" in shelf


def test_a_record_without_checked_scalars_skips_the_scalar_helpers(tmp_path):
    Compiler.from_file(project(tmp_path / "module", "record Label { text: string; on: bool; }\n")).generate("dart", tmp_path / "dart")
    record = (tmp_path / "dart/dart/lib/src/web/demo_label.dart").read_text(encoding="utf-8")

    assert "scalar_values" not in record


def test_web_dates_times_and_record_collections_use_only_web_support(tmp_path):
    source = "record Visit { day: date; start: timestamp; length: duration; tags: set<string>; id: uuid; }\ninterface Planner +cpp { static make(): Planner; postpone(visit: Visit): Visit; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    visit = (tmp_path / "dart/dart/lib/src/web/demo_visit.dart").read_text(encoding="utf-8")

    assert "record_list_codec" not in visit
    assert "scalar_values" not in visit
    assert "bridge.construct('PolyGlueDate', [value.day.year.toJS, value.day.month.toJS, value.day.day.toJS]), bridge.bigint(value.start.microsecondsSinceEpoch), bridge.bigint(value.length.nanoseconds)" in visit
    day = "PolyGlueDate.fromDaysSinceEpoch((bridge.field(bridge.field(value, 'day') as JSObject, 'epochDays') as JSNumber).toDartInt)"
    start = "PolyGlueTimestamp.fromMicrosecondsSinceEpoch(bridge.dartBigInt(bridge.field(value, 'start')))"
    assert f"{day}, {start}, PolyGlueDuration.fromNanoseconds(bridge.dartBigInt(bridge.field(value, 'length')))" in visit
    assert "value.id.toString().toJS" in visit and "PolyGlueUuid.parse((bridge.field(value, 'id') as JSString).toDart)" in visit


def test_web_variants_cross_as_tagged_objects(tmp_path):
    source = "variant Shape { Dot; Size: int8; Label: string; }\ninterface Canvas +cpp { static make(): Canvas; draw(shape: Shape): list<Shape>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    shape = (tmp_path / "dart/dart/lib/src/web/demo_shape.dart").read_text(encoding="utf-8")

    assert "dart:ffi" not in shape and "import 'package:polyglue_support/scalar_values.dart';" in shape
    assert "ShapeSize(value: final payload) => bridge.options({'tag': 'Size'.toJS, 'value': payload.toJS})," in shape
    assert "'Dot' => const ShapeDot()," in shape and "_ => throw const PolyGlueError(PolyGlueStatus.invalidDescriptor)," in shape


def test_web_generic_instances_and_aliases_use_the_javascript_instance_names(tmp_path):
    source = "record Box<T> { value: T; }\nspecialize Box<string> as Label;\ninterface Shelf +cpp { static make(): Shelf; keep(label: Label): Box<int32>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    lib = tmp_path / "dart/dart/lib"
    barrel = (lib / "demo_web.dart").read_text(encoding="utf-8")

    assert "export 'src/demo_label.dart' if (dart.library.js_interop) 'src/web/demo_label.dart';" in barrel
    assert "import 'demo_box_string.dart';" in (lib / "src/web/demo_label.dart").read_text(encoding="utf-8")
    assert "bridge.construct('BoxString', [value.value.toJS])" in (lib / "src/web/demo_box_string.dart").read_text(encoding="utf-8")


def test_web_records_import_the_interfaces_they_hold(tmp_path):
    source = "interface Pen +cpp { static make(): Pen; ink(): int32; }\nrecord Desk { pen: Pen; spare: optional<Pen>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    desk = (tmp_path / "dart/dart/lib/src/web/demo_desk.dart").read_text(encoding="utf-8")

    assert "import 'demo_pen.dart';" in desk and "polyglue_exchange" not in desk and "_adapter.dart" not in desk
    assert "bridge.construct('Desk', [polyglueWebLendPen(bridge, value.pen), bridge.options({ 'spare': switch (value.spare) { final present1? => polyglueWebLendPen(bridge, present1), null => null } })]);" in desk
    assert "Desk(polyglueWebAdoptPen(bridge, bridge.field(value, 'pen') as JSObject), spare: " in desk


def test_web_records_read_defaulted_fields_as_supplied_values(tmp_path):
    source = "record Plan { days: list<int32> = [1]; budget: int64 = 9007199254740993; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    plan = (tmp_path / "dart/dart/lib/src/web/demo_plan.dart").read_text(encoding="utf-8")

    assert "Plan(days: polyglueFields.FieldValue([for (final item1 in (bridge.field(value, 'days') as JSArray<JSAny?>).toDart) (item1 as JSNumber).toDartInt]), budget: polyglueFields.FieldValue(bridge.dartBigInt(bridge.field(value, 'budget'))));" in plan


def test_web_interfaces_dart_implements_declare_the_static_operations_cpp_answers(tmp_path):
    source = "interface Clock +cpp +dart { static async sync(offset: int32): int64; now(): int64; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    clock = (tmp_path / "dart/dart/lib/src/web/demo_clock.dart").read_text(encoding="utf-8")

    assert "abstract interface class Clock {\n" in clock and "\n    static Future<BigInt> sync(int offset) => polyglueWebStaticClockSync(offset);\n\n    BigInt now();\n}" in clock


def test_web_async_operations_dart_implements_answer_with_a_promise(tmp_path):
    source = "interface Waiter +cpp +dart +js { async wait(steps: int32): int64; async rest(): void; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    waiter = (tmp_path / "dart/dart/lib/src/web/demo_waiter.dart").read_text(encoding="utf-8")

    assert "'wait': ((JSAny? polyglueArgument1) => bridge.serve(() => value.wait((polyglueArgument1 as JSNumber).toDartInt), (result) => bridge.bigint(result))).toJS," in waiter
    assert "'rest': (() => bridge.serve(() => value.rest(), (_) => null)).toJS," in waiter


def test_web_tokens_cross_as_the_abort_signal_of_their_source(tmp_path):
    source = "interface Clinic +cpp { static make(): Clinic; checkup(cancellation: CancellationToken): int32; }\ninterface Lantern +dart { trim(cancellation: CancellationToken): int32; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    clinic = (tmp_path / "dart/dart/lib/src/web/demo_clinic.dart").read_text(encoding="utf-8")
    lantern = (tmp_path / "dart/dart/lib/src/web/demo_lantern.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/demo_web.dart").read_text(encoding="utf-8")

    assert "import 'package:polyglue_support/web_cancellation.dart';" in clinic and "[polyglueArgument1.abortSignal]" in clinic
    assert "export 'package:polyglue_support/cancellation.dart' if (dart.library.js_interop) 'package:polyglue_support/web_cancellation.dart';" in barrel
    assert "value.trim(CancellationToken.received(polyglueArgument1 as JSObject))" in lantern


def test_web_functions_cross_to_native_code_as_javascript_functions(tmp_path):
    source = "record Item { name: string; }\ncallback Each(item: Item, index: int32): bool;\ninterface Shelf +cpp { static make(): Shelf; walk(each: Each): int32; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    lib = tmp_path / "dart/dart/lib"
    shelf = (lib / "src/web/demo_shelf.dart").read_text(encoding="utf-8")

    assert "import 'demo_item.dart';" in shelf
    assert "[((JSAny? level1Argument1, JSAny? level1Argument2) { try { bridge.ensureOpen(); final result1 = polyglueArgument1(polyglueWebReadItem(bridge, level1Argument1 as JSObject), (level1Argument2 as JSNumber).toDartInt); return result1.toJS; } catch (error) { bridge.fail(error); } }).toJS]" in shelf
    assert "typedef Each = bool Function(Item item, int index);" in (lib / "src/web/demo_each.dart").read_text(encoding="utf-8")
    assert "Each" not in (lib / "src/web/service_registry.dart").read_text(encoding="utf-8")


def test_web_implementations_call_native_callbacks_through_the_bridge(tmp_path):
    source = "callback Go(step: int32): bool;\ncallback Done(): void;\ninterface Job +dart { run(go: Go, done: Done): void; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    job = (tmp_path / "dart/dart/lib/src/web/demo_job.dart").read_text(encoding="utf-8")

    assert "(int level1Argument1) => (bridge.invoke(polyglueArgument1 as JSFunction, [level1Argument1.toJS]) as JSBoolean).toDart" in job
    assert "() { bridge.invoke(polyglueArgument2 as JSFunction, []); }" in job


def test_web_call_only_hierarchies_share_one_library_and_adopt_the_most_derived_view(tmp_path):
    source = "interface Shelf +cpp { static make(): Shelf; label(): string; }\ninterface Bookcase : Shelf +cpp { books(): int32; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    web = tmp_path / "dart/dart/lib/src/web"
    shelf = (web / "demo_shelf.dart").read_text(encoding="utf-8")
    bookcase = (web / "demo_bookcase.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/demo_web.dart").read_text(encoding="utf-8")

    # Dart lets a class extend a class with a private constructor only inside its library, so the derived proxy is a part of its base's library.
    assert "part 'demo_bookcase.dart';" in shelf and "\n\npart of 'demo_shelf.dart';\n" in bookcase
    assert "abstract base class Bookcase extends Shelf {\n    /// Only generated proxies construct it, including the proxies of a derived interface in another module.\n    const Bookcase.polyglue() : super.polyglue();" in bookcase
    assert "final asBookcase = bridge.cast('Bookcase', value);" in shelf
    assert "final class _BookcaseProxy extends Bookcase implements WebReference {" in bookcase and "bridge.call(webObject, 'label', [])" in bookcase
    assert "export 'src/demo_bookcase.dart' if (dart.library.js_interop) 'src/web/demo_shelf.dart' show Bookcase;" in barrel


def test_web_implementations_of_derived_interfaces_offer_every_operation(tmp_path):
    source = "interface Lamp +dart { glow(): int32; }\ninterface Torch : Lamp +dart { beam(): int32; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    torch = (tmp_path / "dart/dart/lib/src/web/demo_torch.dart").read_text(encoding="utf-8")

    assert "abstract interface class Torch implements Lamp {" in torch and "import 'demo_lamp.dart';" in torch
    assert "'glow': (() {" in torch and "'beam': (() {" in torch


def test_web_buffers_cross_as_the_javascript_data_they_wrap(tmp_path):
    source = "interface Editor +cpp { static make(): Editor; tint(photo: MutableDataView): void; kept(): optional<DataRef>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    editor = (tmp_path / "dart/dart/lib/src/web/demo_editor.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/demo_web.dart").read_text(encoding="utf-8")

    assert "bridge.call(webObject, 'tint', [polyglueArgument1.jsData]);" in editor
    assert "switch (result) { final present1? => PolyGlueData.wrap(present1 as JSObject), null => null }" in editor
    assert "export 'package:polyglue_support/polyglue_data.dart' if (dart.library.js_interop) 'package:polyglue_support/web_data.dart';" in barrel


# A callback held by a record is wrapped where the record converts, so that file imports what the callback takes and calls it once for each answer.
def test_a_record_that_holds_a_callback_converts_what_the_callback_takes(tmp_path):
    source = "interface Node +cpp { name(): string; }\nrecord Row { id: int32; }\ncallback Next(node: Node, row: Row): optional<bytes>;\nrecord Walk { next: Next; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    walk = (tmp_path / "dart/dart/lib/src/web/demo_walk.dart").read_text(encoding="utf-8")

    assert "import 'dart:typed_data';" in walk and "import 'demo_node.dart';" in walk and "import 'demo_row.dart';" in walk
    assert walk.count("bridge.invoke(") == 1


# A type of the module may be called like a class of the web support, which its files then read through a prefix.
def test_a_web_type_may_share_the_name_of_a_support_class(tmp_path):
    source = "record WebBridge { id: int32; }\ninterface Probe +cpp { static make(): Probe; take(bridge: WebBridge): void; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    record = (tmp_path / "dart/dart/lib/src/web/demo_web_bridge.dart").read_text(encoding="utf-8")

    assert "JSObject polyglueWebWriteWebBridge(polyglueNames.WebBridge bridge, WebBridge value) {" in record


def test_web_streams_read_the_async_iterable_a_call_returns(tmp_path):
    source = "record Item { name: string; }\ninterface Shelf +cpp { static make(): Shelf; items(): Stream<Item>; async sizes(): Stream<int64>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    shelf = (tmp_path / "dart/dart/lib/src/web/demo_shelf.dart").read_text(encoding="utf-8")

    assert "return bridge.stream(result, (item1) => polyglueWebReadItem(bridge, item1 as JSObject));" in shelf
    assert "return bridge.callAsync(webObject, 'sizes', [], (result) => bridge.stream(result, (item1) => bridge.dartBigInt(item1)));" in shelf


def test_web_implementations_offer_streams_as_async_iterables(tmp_path):
    source = "interface Feed +dart { items(): Stream<int64>; async later(): Stream<string>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    feed = (tmp_path / "dart/dart/lib/src/web/demo_feed.dart").read_text(encoding="utf-8")

    assert "bridge.iterable(result, (item1) => bridge.bigint(item1))" in feed
    assert "bridge.serve(() => value.later(), (result) => bridge.iterable(result, (item1) => item1.toJS))" in feed


def test_web_results_cross_as_ok_objects(tmp_path):
    source = "interface Desk +cpp { static make(): Desk; book(ticket: Result<int32, string>): Result<void, date>; }\n"
    Compiler.from_file(project(tmp_path / "module", source)).generate("dart", tmp_path / "dart")
    desk = (tmp_path / "dart/dart/lib/src/web/demo_desk.dart").read_text(encoding="utf-8")
    barrel = (tmp_path / "dart/dart/lib/demo_web.dart").read_text(encoding="utf-8")

    assert "import 'package:polyglue_support/polyglue_date.dart';" in desk and "import 'package:polyglue_support/void_result.dart';" in desk
    assert "switch (polyglueArgument1) { final outcome1 when outcome1.isSuccess => bridge.options({'ok': true.toJS, 'value': outcome1.value.toJS}), final outcome1 => bridge.options({'ok': false.toJS, 'error': outcome1.error.toJS}) }" in desk
    assert "final outcome1 when (bridge.field(outcome1, 'ok') as JSBoolean).toDart => VoidResult<PolyGlueDate>.success(), final outcome1 => VoidResult<PolyGlueDate>.failure(" in desk
    assert "export 'package:polyglue_support/result.dart';" in barrel


def test_web_values_of_another_module_cross_through_that_module_bridge(tmp_path):
    shared = tmp_path / "shared"
    shared.mkdir()
    (shared / "shared.idl").write_text("record Point { x: int32; }\ninterface Pen +cpp { static make(): Pen; color(): int32; }\n", encoding="utf-8")
    (shared / "module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\ntargets:\n  cpp: {namespace: shared}\n  dart: {package: shared_points, include_prefix: shared, web: true}\n", encoding="utf-8")
    config = project(tmp_path / "module", "import shared.{Point, Pen};\nrecord Line { start: Point; pen: Pen; }\n", extra="dependencies:\n  shared: {path: ../shared/module.yaml}\n")
    Compiler.from_file(config).generate("dart", tmp_path / "dart")
    line = (tmp_path / "dart/dart/lib/src/web/demo_line.dart").read_text(encoding="utf-8")

    # The class of a record or interface of another module lives in that module's JavaScript module, so its bridge carries it.
    assert "import 'package:shared_points/src/web/shared_point.dart';" in line and "import 'package:shared_points/src/web/shared_pen.dart';" in line
    assert "polyglueWebWritePoint(PolyGlue.bridge('shared'), value.start)" in line and "polyglueWebAdoptPen(PolyGlue.bridge('shared'), " in line
    assert "import 'package:polyglue_support/web_polyglue.dart';" in line


@pytest.mark.parametrize(("settings", "code"), [("{web: 1}", "CONFIG_TYPE"), ("{web: true, integer_profile: native}", "CONFIG_VALUE")])
def test_the_web_setting_needs_a_boolean_and_the_portable_integer_profile(tmp_path, settings, code):
    with pytest.raises(SemanticError) as error:
        Compiler.from_file(project(tmp_path / "module", "record Point { x: int32; }\n", settings)).generate("dart", tmp_path / "dart")

    assert error.value.diagnostic.code == code
    assert code == "CONFIG_TYPE" or "targets.dart.web needs targets.dart.integer_profile portable" in str(error.value)
