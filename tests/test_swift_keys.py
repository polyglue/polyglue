from pathlib import Path

from polyglue.compiler import Compiler


def generate(tmp_path: Path, source: str) -> str:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/demo.swift").read_text(encoding="utf-8")


def test_swift_sets_and_maps_use_canonical_text_keys_and_reject_duplicates(tmp_path):
    source = generate(
        tmp_path, "enum Shade { Light = 1 } record Tag { name: string; } record Shelf { labels: set<string>; shades: set<Shade>; tags: map<int32, Tag>; } interface Keys { words(input: set<string>): set<string>; totals(input: map<string, int64>): map<string, int64>; shelves(input: list<Shelf>): list<Shelf>; }"
    )

    assert "public let labels: Swift.Set<PolyGlueTextKey>" in source
    assert "public let shades: Swift.Set<Shade>" in source
    assert "public let tags: Swift.Dictionary<Swift.Int32, Tag>" in source
    assert "func totals(input: Swift.Dictionary<PolyGlueTextKey, Swift.Int64>) throws -> Swift.Dictionary<PolyGlueTextKey, Swift.Int64>" in source
    assert "let items = try value.map { (item) throws -> polyglue_bytes_view in arena.text(item.text) }" in source
    assert "demo_map_6_string_int64_entry(key: arena.text(entry.key.text), value: entry.value)" in source
    assert "demo_map_5_int32_tag_entry(key: entry.key, value: try polyglueToNative(entry.value, in: arena))" in source
    assert "let key = PolyGlueTextKey(try PolyGlueSupport.Values.text(item))" in source
    assert "guard result.insert(key).inserted else {" in source
    assert "guard result.updateValue(try polyglueFromNative(item.value), forKey: key) == nil else {" in source


def test_an_optional_set_follows_the_set_layout_it_embeds(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text("interface Keys { maybe(input: optional<set<int16>>): optional<map<string, list<int32>>>; }", encoding="utf-8")
    plan = Compiler.from_file(config).generate("c", tmp_path / "c")
    header = (tmp_path / "c/demo.h").read_text(encoding="utf-8")

    assert plan
    assert header.index("} demo_set_int16;") < header.index("} demo_optional_set_int16;")
    assert header.index("} demo_map_6_string_list_int32;") < header.index("} demo_optional_map_6_string_list_int32;")


def test_swift_overloads_differ_by_labels_or_types(tmp_path):
    source = generate(tmp_path, "interface Keys +cpp { static make(id: int32): Keys; static make(name: string): Keys; find(id: int32): string; find(name: string): int32; find(id: int64): string; }")

    assert "public static func make(id polyglueArg1: Swift.Int32) throws -> Keys {" in source
    assert "public static func make(name polyglueArg1: Swift.String) throws -> Keys {" in source
    assert "public func find(id polyglueArg1: Swift.Int32) throws -> Swift.String {" in source
    assert "public func find(id polyglueArg1: Swift.Int64) throws -> Swift.String {" in source
    assert "public func find(name polyglueArg1: Swift.String) throws -> Swift.Int32 {" in source


def test_swift_support_helpers_do_not_reserve_user_type_names(tmp_path):
    source = generate(tmp_path, "record Error { code: int32; } record PolyGlueValue { text: string; } record Unmanaged { flag: bool; } enum Arena { First = 1 } interface Lookup { find(id: int32): Error; find(name: string): PolyGlueValue; pick(arena: Arena): Unmanaged; }")

    assert "public struct Error: Swift.Sendable" in source and "public struct PolyGlueValue: Swift.Sendable" in source
    assert "PolyGlueSupport.Values.text(" in source and "Swift.Unmanaged.passRetained(storage as Swift.AnyObject)" in source
    assert "PolyGlueValue." not in source.replace("public struct PolyGlueValue", "").replace("-> PolyGlueValue", "")


def test_a_module_whose_only_foundation_use_is_uuid_imports_foundation(tmp_path):
    source = generate(tmp_path, "interface Orders { id(): uuid; }")

    assert "import Foundation\n" in source
    assert "Foundation.UUID" in source
