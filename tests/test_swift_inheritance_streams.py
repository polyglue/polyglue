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
    return (tmp_path / "swift/demo.swift").read_text(encoding="utf-8")


def example(tmp_path: Path, name: str) -> str:
    files = Compiler.from_file(ROOT / f"examples/apple/{name}/module.yaml").generate("swift", tmp_path / "swift")
    source = next(file for file in files if file.endswith(".swift") and file != "Package.swift")
    return (tmp_path / "swift" / source).read_text(encoding="utf-8")


def test_inheritance_refines_protocols_subclasses_call_only_classes_and_adopts_the_most_derived_view(tmp_path):
    source = example(tmp_path, "inheritance")

    # A call-only class is open, because a module that imports this one may derive from it.
    assert "public protocol Animal: Resident, Swift.Sendable, PolyGlueInherited {" in source
    assert "open class Dog: Animal, PolyGlueSupport.ProviderBacked, @unchecked Swift.Sendable {" in source
    assert "open class Shape: PolyGlueSupport.ProviderBacked, @unchecked Swift.Sendable {" in source
    assert "open class Square: Shape, @unchecked Swift.Sendable {" in source

    # A received name becomes the deepest interface its provider advertises.
    adopt = source[source.index("package func polyglueAdopt_zoo_resident(") :]
    assert adopt.index("zoo_dog_contract()") < adopt.index("zoo_animal_contract()")
    assert "return try polyglueAdopt_zoo_resident(PolyGlueSupport.Provider(holding: result))" in source

    # A Swift animal binds a nested table whose inherited entry reads the animal storage.
    assert "base: zoo_resident_table(header: polyglue_abi_header(abiVersion: POLYGLUE_ABI_VERSION, structSize: Swift.UInt32(Swift.MemoryLayout<zoo_resident_table>.size)), name: polyglue_swift_zoo_animal_zoo_resident_name)" in source
    assert "package func polyglue_swift_zoo_animal_zoo_resident_name(" in source
    # A Swift animal lent as a resident binds as the most derived protocol it implements, through the default each derived protocol gives, so a module that imports this one can add deeper ones.
    provide = source[source.index("extension Animal {") :]
    assert "    public func polyglueProvide(to binding: PolyGlueBinding) throws {\n        binding.provider = try polyglueBind(self, in: binding.context)\n" in provide
    assert "    if let inherited = value as? any PolyGlueInherited {\n" in source
    assert "    public static func cast(_ value: any Resident, to type: (any Animal).Type) throws -> (any Animal & Swift.Sendable)? {" in source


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
    fields = "a: Box<bool>; b: Box<date>; c: Box<uuid>; d: Box<bytes>; g: Box<list<int32>>; h: Box<Tag>; i: Box<Kind>; j: Box<uint8>; k: Box<Box<int64>>; l: Box<string>; m: Box<list<Tag>>; n: Box<optional<Tag>>;"
    source = generate(tmp_path, f"record Tag {{ id: int32; }} enum Kind {{ One = 1 }} record Box<T> {{ item: T; }} record Holder {{ {fields} }} interface Store {{ save(holder: Holder): void; }}")

    for name in ("BoxBool", "BoxDate", "BoxUuid", "BoxData", "BoxInt32List", "BoxTag", "BoxKind", "BoxUInt8", "BoxBoxInt64", "BoxString", "BoxTagList", "BoxOptionalTag"):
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


# Retaining the token can fail, so the provider entry reports the failure instead of throwing.
def test_an_async_swift_implementation_reports_a_token_it_cannot_retain(tmp_path):
    source = generate(tmp_path, "interface Feed +swift { async load(cancellation: CancellationToken): int32; }")

    assert "    do {\n        let input1: PolyGlueCancellationToken = try PolyGlueCancellationToken(retaining: arg1)\n        PolyGlueSupport.AsyncExecution.start(" in source


# Swift rejects an optional after an existential composition without parentheses.
def test_an_async_swift_call_receives_an_interface_in_a_parenthesized_optional(tmp_path):
    source = generate(tmp_path, "interface Item +swift { count(): int32; } interface Feed +cpp { async find(): Item; }")

    assert "var output: (any Item & Swift.Sendable)?" in source


def test_streams_read_and_feed_native_streams(tmp_path):
    source = example(tmp_path, "streams")

    assert "public func readings(count: Swift.Int32) throws -> PolyGlueStream<Reading> {" in source
    assert "return try PolyGlueStream(source: result, take: polyglueTake_telemetry_stream_reading)" in source
    assert "if status == POLYGLUE_CANCELLED {\n        return .end(.cancelled, nil)" in source
    assert "let source = try PolyGlueSupport.StreamPump.source(value, offer: polyglueOffer_telemetry_stream_int64)" in source
    assert "    PolyGlueSupport.Values.withView(value) { native in\n        telemetry_stream_string_offer(producer, native)" in source
    assert "return .item(try PolyGlueData(retaining: event.value))" in source
    assert "    telemetry_stream_data_ref_offer(producer, value.borrow())" in source


# The completion adopts the source of a stream an async Swift implementation returns.
def test_swift_async_implementations_return_streams(tmp_path):
    source = generate(tmp_path, "interface Feed +swift { async items(): Stream<int64>; }")

    assert "let source = try PolyGlueSupport.StreamPump.source(value, offer: polyglueOffer_demo_stream_int64)\n        _ = demo_feed_items_complete(completion, source)" in source
