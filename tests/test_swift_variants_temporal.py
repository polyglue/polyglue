from pathlib import Path

from polyglue.compiler import Compiler

ROOT = Path(__file__).resolve().parents[1]


def generate(tmp_path: Path, source: str) -> str:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")


def test_swift_variants_are_enums_with_associated_values_that_reject_unknown_tags(tmp_path):
    source = generate(tmp_path, "record User { name: string; } variant Reply { Found: User; NotFound; Count: int32; } variant Toggle { On; Off; } interface Service { find(id: int32): Reply; flip(toggle: Toggle): Toggle; }")

    assert "public enum Reply: Swift.Sendable {\n    case found(User)\n    case notFound\n    case count(Swift.Int32)\n}" in source
    assert "public enum Toggle: Swift.Sendable {\n    case on\n    case off\n}" in source
    assert "package func polyglueWithNative<Result>(_ value: Reply, _ body: (polyglue_demo_variant_reply) throws -> Result) rethrows -> Result {" in source
    assert "        return try polyglueWithNative(payload) { polyglueView1 in\n            native.payload.found = polyglueView1\n            return try body(native)\n        }" in source
    assert "package func polyglueToNative(_ value: Toggle) -> polyglue_demo_variant_toggle {" in source
    assert "package func polyglueFromNative(_ value: polyglue_owned_polyglue_demo_variant_reply) throws -> Reply {\n    guard value.initialized == 1 else {" in source
    assert "    case 2:\n        return .count(value.payload.count)\n    default:\n        throw PolyGlueRuntimeError(.invalidDescriptor)" in source
    assert "return try polyglueFromNative(result)" in source


def test_swift_variants_inside_record_lists_convert_in_the_arena(tmp_path):
    source = generate(tmp_path, "variant Reply { Text: string; Empty; } record Page { replies: list<Reply>; } interface Service { echo(page: Page): Page; }")

    assert "package func polyglueToNative(_ value: Reply, in arena: PolyGlueSupport.Arena) throws -> polyglue_demo_variant_reply {" in source
    assert "        native.tag = 0\n        native.payload.text = arena.text(payload)" in source


def test_swift_temporal_values_use_exact_wrappers_and_validate_dates(tmp_path):
    source = generate(tmp_path, "record Event { day: date; at: timestamp; length: duration; reminder: optional<timestamp>; } interface Calendar { next(day: date): date; shift(at: timestamp, by: duration): timestamp; echo(event: Event): Event; }")

    assert "    public let day: PolyGlueDate\n    public let at: PolyGlueTimestamp\n    public let length: PolyGlueDuration\n    public let reminder: PolyGlueTimestamp?" in source
    assert "polyglue_demo_call_calendar_next(owner, polyglueArg1.epochDays, &result, &polyglueDetails)" in source
    assert "polyglue_demo_call_calendar_shift(owner, polyglueArg1.microseconds, polyglueArg2.nanoseconds, &result, &polyglueDetails)" in source
    assert "return try PolyGlueDate(epochDays: result)" in source
    assert "return PolyGlueTimestamp(microseconds: result)" in source
    assert "length: PolyGlueDuration(nanoseconds: value.length)" in source
    assert "package func polyglueFromNative(_ value: polyglue_demo_value_event) throws -> Event" in source


def test_swift_enum_cases_and_flags_members_are_camel_case(tmp_path):
    source = generate(tmp_path, "enum Mood { HTTPReady = 1, Default = 2 } flags Access { ReadOnly = 1 } record Settings { mood: Mood = Mood.HTTPReady; access: Access = Access.ReadOnly; } interface Service { run(settings: Settings): Settings; }")

    assert "    case httpReady = 1\n    case `default` = 2" in source
    assert "public static let readOnly: Self = Self(rawValue: 1)" in source
    assert "mood polyglueField1: Mood = Mood.httpReady, access polyglueField2: Access = Access.readOnly" in source


def test_swift_timeline_example_generates_variants_and_temporal_types(tmp_path):
    Compiler.from_file(ROOT / "examples/apple/timeline/module.yaml").generate("swift", tmp_path / "swift")
    source = (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")

    assert "public enum Signal: Swift.Sendable {\n    case on\n    case off\n    case level(Swift.UInt8)\n}" in source
    assert "func later(day polyglueArg1: PolyGlueDate, by polyglueArg2: PolyGlueDuration) async throws -> Reply" in source
