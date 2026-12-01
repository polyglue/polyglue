from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

ROOT = Path(__file__).resolve().parents[1]


def generate(tmp_path: Path, source: str) -> str:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")


def example(tmp_path: Path, name: str) -> str:
    Compiler.from_file(ROOT / f"examples/apple/{name}/module.yaml").generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")


def test_inheritance_refines_protocols_subclasses_call_only_classes_and_adopts_the_most_derived_view(tmp_path):
    source = example(tmp_path, "inheritance")

    assert "public protocol Animal: Named, Swift.Sendable {" in source
    assert "public final class Dog: Animal, PolyGlueSupport.ProviderBacked, Swift.Sendable {" in source
    assert "public class Shape: PolyGlueSupport.ProviderBacked, @unchecked Swift.Sendable {" in source
    assert "public final class Square: Shape, @unchecked Swift.Sendable {" in source

    # A received name becomes the deepest interface its provider advertises.
    adopt = source[source.index("package func polyglueAdopt_polyglue_zoo_interface_named(") :]
    assert adopt.index("polyglue_zoo_interface_dog_contract()") < adopt.index("polyglue_zoo_interface_animal_contract()")
    assert "return try polyglueAdopt_polyglue_zoo_interface_named(PolyGlueSupport.Provider(taking: result))" in source

    # A Swift animal binds a nested table whose inherited entry reads the animal storage.
    assert "base: polyglue_zoo_interface_named_table(header: polyglue_abi_header(abiVersion: POLYGLUE_ABI_VERSION, structSize: Swift.UInt32(Swift.MemoryLayout<polyglue_zoo_interface_named_table>.size)), name: polyglue_swift_polyglue_zoo_interface_animal_polyglue_zoo_call_named_name)" in source
    assert "package func polyglue_swift_polyglue_zoo_interface_animal_polyglue_zoo_call_named_name(" in source
    assert "if let derived = value as? any Animal {" in source
    assert "if let backed = value as? any PolyGlueSupport.ProviderBacked {" in source


def test_an_interface_swift_implements_cannot_inherit_one_swift_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Swift implements Child but only calls its base Base"):
        generate(tmp_path, "interface Base +cpp { name(): string; } interface Child : Base +swift { legs(): int32; }")


def test_generic_instances_are_concrete_structs_named_from_their_arguments(tmp_path):
    source = example(tmp_path, "generics")

    assert "public struct PageTag: Swift.Sendable {" in source
    assert "public struct PagePageInt32: Swift.Sendable {" in source
    assert "public struct PairTagKind: Swift.Sendable {" in source
    assert "public typealias TagPage = PageTag" in source
    assert "func read(page: PageTag) throws -> Swift.Int64" in source


def test_generic_instance_names_cover_every_argument_kind(tmp_path):
    fields = "a: Box<bool>; b: Box<date>; c: Box<uuid>; d: Box<bytes>; g: Box<list<int32>>; h: Box<Tag>; i: Box<Kind>; j: Box<uint8>; k: Box<Box<int64>>; l: Box<string>;"
    source = generate(tmp_path, f"record Tag {{ id: int32; }} enum Kind {{ One = 1 }} record Box<T> {{ item: T; }} record Holder {{ {fields} }} interface Store {{ save(holder: Holder): void; }}")

    for name in ("BoxBool", "BoxDate", "BoxUuid", "BoxData", "BoxInt32List", "BoxTag", "BoxKind", "BoxUInt8", "BoxBoxInt64", "BoxString"):
        assert f"public struct {name}: Swift.Sendable {{" in source


def test_a_generic_instance_name_that_matches_another_type_is_rejected(tmp_path):
    with pytest.raises(SemanticError, match="Swift type name is used twice: BoxInt32"):
        generate(tmp_path, "record BoxInt32 { value: int32; } record Box<T> { item: T; } interface Store { save(box: Box<int32>, other: BoxInt32): void; }")


def test_cancellation_tokens_cross_as_wrappers_that_cannot_cancel(tmp_path):
    source = example(tmp_path, "cancellation")

    assert "func fetch(size: Swift.Int32, cancellation: PolyGlueCancellationToken) throws -> Swift.Int32" in source
    assert "polyglueArg2.borrow()" in source
    assert "try PolyGlueCancellationToken(retaining: arg2)" in source
    assert "public typealias PolyGlueCancellationSource = PolyGlue.PolyGlueCancellationSource" in source


def test_streams_read_and_feed_native_streams(tmp_path):
    source = example(tmp_path, "streams")

    assert "public func readings(count polyglueArg1: Swift.Int32) throws -> PolyGlueStream<Reading> {" in source
    assert "return PolyGlueStream(source: result, take: polyglueTake_polyglue_telemetry_stream_value_reading)" in source
    assert "if status == POLYGLUE_CANCELLED {\n        return .end(.cancelled)" in source
    assert "let source = try PolyGlueSupport.StreamPump.source(value, offer: polyglueOffer_polyglue_telemetry_stream_int64)" in source
    assert "    PolyGlueSupport.Values.withView(value) { native in\n        polyglue_telemetry_stream_string_offer(producer, native)" in source


def test_swift_streams_reject_references_and_async_implementations(tmp_path):
    with pytest.raises(SemanticError, match="Swift streams of interface references or buffers are not implemented"):
        generate(tmp_path, "interface Item { name(): string; } interface Feed { items(): Stream<Item>; }")

    with pytest.raises(SemanticError, match="Swift implementations of async operations that return a stream are not implemented: Feed"):
        generate(tmp_path, "interface Feed +swift { async items(): Stream<int64>; }")
