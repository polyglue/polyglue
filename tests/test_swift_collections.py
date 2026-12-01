from pathlib import Path

from polyglue.compiler import Compiler

ROOT = Path(__file__).resolve().parents[1]


def generate(tmp_path: Path, source: str) -> str:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")


def test_swift_constants_are_exact_camel_case_values(tmp_path):
    Compiler.from_file(ROOT / "examples/apple/collections/module.yaml").generate("swift", tmp_path / "swift")
    source = (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")

    assert "public let maxItems: Swift.UInt32 = 128" in source
    assert "public let smallest: Swift.Int64 = -9223372036854775808" in source
    assert "public let largest: Swift.UInt64 = 18446744073709551615" in source
    assert "public let negativeZero: Swift.Float = Swift.Float(bitPattern: 2147483648)" in source
    assert "public let weights: Swift.ContiguousArray<Swift.Double> = Swift.ContiguousArray<Swift.Double>([Swift.Double(bitPattern: 4602678819172646912), Swift.Double(bitPattern: 9223372036854775808)" in source
    assert "public let modes: Swift.Array<Mode> = Swift.Array<Mode>([Mode.pending, Mode.active])" in source
    assert "public let defaultMode: Mode = Mode.active" in source


def test_swift_enum_and_flags_lists_cross_as_validated_raw_values(tmp_path):
    source = generate(tmp_path, "enum Mode { Ready = 7 } flags Access { Read = 1 } interface Service { run(input: list<Mode>, grants: list<Access>): list<Mode>; }")

    assert "try PolyGlueSupport.Arrays.withView(value.map { $0.rawValue })" in source
    assert "let raw = try PolyGlueSupport.Arrays.copyList(view, kind: POLYGLUE_LIST_I32, as: Swift.Int32.self)" in source
    assert "return Swift.Array<Mode>(try raw.map { (item: Swift.Int32) throws -> Mode in try polyglueFromNative(item) })" in source
    assert "as: Swift.UInt32.self" in source and "as: Mode.self" not in source


def test_swift_record_lists_convert_elements_in_an_arena(tmp_path):
    source = generate(tmp_path, "record Player { name: string; } record Board { scores: list<optional<int32>>; rounds: list<list<int32>>; teams: list<list<Player>>; } interface Listener { heard(board: Board): void; } interface League { echo(board: Board): Board; all(listeners: list<Listener>): list<Listener>; }")

    assert "private func polyglueToNative(_ value: Swift.Array<Swift.Array<Player>>, in arena: PolyGlueSupport.Arena) throws -> polyglue_demo_list_list_value_player {" in source
    assert "private func polyglueToNative(_ value: Player, in arena: PolyGlueSupport.Arena) throws -> polyglue_demo_value_player {" in source
    assert "polyglue_demo_value_player(name: arena.text(value.name))" in source
    assert "polyglue_demo_optional_int32_some(value)" in source
    assert "polyglue_private_array_polyglue_demo_list_int32(arena.array(item))" in source
    assert "(item: any Listener & Swift.Sendable) throws -> polyglue_token in arena.lend(try polyglueLend(item))" in source
    assert "return polyglue_demo_list_value_player(items: arena.buffer(items), count: Swift.UInt64(items.count))" in source
    assert "private func polyglueFromNative_polyglue_demo_list_value_player(_ value: polyglue_owned_polyglue_demo_list_value_player) throws -> Swift.Array<Player> {" in source
    assert "guard value.count <= Swift.UInt64(Swift.Int.max), value.count == 0 || value.items != nil else {" in source
    assert source.count("private func polyglueToNative(_ value: Swift.Array<Player>, in arena: PolyGlueSupport.Arena)") == 1
