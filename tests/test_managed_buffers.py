import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
record Frame { width: int32; data: DataRef; }
interface Processor +cpp {
    static create(): Processor;
    process(width: int32, data: DataView): DataRef;
    processInPlace(data: MutableDataView): void;
    both(source: DataView, target: MutableDataView): void;
    convert(frame: Frame): Frame;
    keep(data: DataRef): void;
}
"""

TARGETS = {"swift": "swift: {module: Shop}", "objc": "objc: {}", "kotlin": "kotlin: {package: shop}"}


def generate(tmp_path, target, source):
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets:\n  {TARGETS.get(target, target + ': {}')}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    output = tmp_path / target
    Compiler.from_file(config).generate(target, output)
    return output


def test_swift_views_borrow_data_in_place_and_a_data_ref_owns_native_bytes(tmp_path):
    swift = (generate(tmp_path, "swift", SOURCE) / "shop.swift").read_text(encoding="utf-8")

    assert "public func process(width polyglueArg1: Swift.Int32, data polyglueArg2: Foundation.Data) throws -> PolyGlueData {" in swift
    assert "public func processInPlace(data polyglueArg1: inout Foundation.Data) throws {" in swift
    assert "PolyGlueSupport.Values.withMutableView(&polyglueArg1) { polyglueView1 in" in swift
    assert "PolyGlueSupport.Values.withView(polyglueArg1) { polyglueView1 in" in swift
    assert "return PolyGlueData(taking: result)" in swift
    assert "polyglueArg1.borrow()" in swift
    assert "public let data: PolyGlueData" in swift
    assert "data: try PolyGlueData(retaining: value.data)" in swift
    assert "public typealias PolyGlueData = PolyGlue.PolyGlueData" in swift


def test_objc_views_pass_the_bytes_of_ns_data_and_a_data_ref_is_an_owner_object(tmp_path):
    objc = generate(tmp_path, "objc", SOURCE) / "objc"
    header = (objc / "shop-processor.h").read_text(encoding="utf-8")
    source = (objc / "shop-processor.mm").read_text(encoding="utf-8")
    record = (objc / "shop-frame.mm").read_text(encoding="utf-8")

    assert "#import <polyglue/objc-data.h>" in header
    assert "- (nullable PolyGlueObjcData *)process:(int32_t)arg1 data:(NSData *)arg2 error:" in header
    assert "- (BOOL)processInPlace:(NSMutableData *)arg1 error:" in header
    assert "::polyglue::abi::BytesView{static_cast<const uint8_t *>((arg2).bytes), (arg2).length}" in source
    assert "::polyglue::abi::MutableBytesView{static_cast<uint8_t *>((arg1).mutableBytes), (arg1).length}" in source
    assert "polyglue::ObjcData::adopt(result)" in source
    assert "data:polyglue::ObjcData::retain(value.data)" in record
    assert "polyglue::ObjcValues&) {" in record


def test_kotlin_views_lend_a_data_ref_under_a_scoped_lease_in_the_jni_glue(tmp_path):
    bundle = generate(tmp_path, "kotlin", SOURCE)
    glue = (bundle / "shop-kotlin.cpp").read_text(encoding="utf-8")
    interface = (bundle / "kotlin/shop/Processor.kt").read_text(encoding="utf-8")
    binding = (bundle / "kotlin/shop/ProcessorBinding.kt").read_text(encoding="utf-8")

    assert "fun `process`(`width`: kotlin.Int, `data`: polyglue.support.PolyGlueData): polyglue.support.PolyGlueData" in interface
    assert "polyglueExchange.held.add(`data`)" in binding
    assert "polyglueExchange.held.add(`frame`)" in binding
    assert "polyglueExchange.held.add(`width`)" not in binding
    assert "polyglue::detail::DataLease::read(argument2, [&](::polyglue::abi::BytesView view2) noexcept {" in glue
    assert "polyglue::detail::DataLease::write(argument1, [&](::polyglue::abi::MutableBytesView view1) noexcept {" in glue
    assert "return polyglue::detail::DataLease::write(argument2, [&](::polyglue::abi::MutableBytesView view2) noexcept {" in glue
    assert "return shop_processor_both(owner, view1, view2, &details);" in glue
    assert "polyglue_data_release(nativeResult);" in glue
    assert "const auto kept = static_cast<::polyglue::Status>(polyglue_data_retain(value.data, &retained));" in glue
    assert "polyglue_data_release(::polyglue::abi::Token{" in glue


# A view lent to a JVM implementation ends with its call, so the glue lends it through a loan the runtime revokes, and the implementation borrows it. A DataRef it receives is retained, and one it returns is a new reference the glue releases after the caller retains it.
def test_kotlin_implementations_borrow_views_retain_data_refs_and_transfer_results(tmp_path):
    output = generate(tmp_path, "kotlin", "callback Tint(photo: MutableDataView): DataRef; interface Retoucher +kotlin { measure(photo: DataView, scale: int32): uint32; pin(photo: DataRef): void; print(size: int32): DataRef; } interface Darkroom +cpp { tint(tint: Tint): void; }")
    binding = (output / "kotlin/shop/RetoucherBinding.kt").read_text(encoding="utf-8")
    callback = (output / "kotlin/shop/TintBinding.kt").read_text(encoding="utf-8")
    glue = (output / "shop-kotlin.cpp").read_text(encoding="utf-8")

    assert "provider.`measure`(polyglue.support.PolyGlueData.borrowed(input, 0), input[4].toInt())" in binding
    assert "provider.`pin`(polyglue.support.PolyGlueData.retained(input, 0))" in binding
    assert "value.transfer().copyInto(output, 0)" in binding
    assert "val value = provider(polyglue.support.PolyGlueData.borrowed(input, 0))" in callback and "value.transfer().copyInto(output, 0)" in callback
    assert "const polyglue::detail::DataLoan loan1(arg1);" in glue and "words.data()[0] = polyglue::jni::Values::encode(loan1.owner().origin[0]);" in glue
    assert "const auto released = static_cast<::polyglue::Status>(polyglue_data_release(value));" in glue


@pytest.mark.parametrize(
    ("target", "source", "message"),
    [
        ("swift", "callback Visit(data: DataRef): void; interface Walker +cpp { walk(visit: Visit): void; }", "Swift closures and async implementations of operations with buffers are not implemented: Visit"),
        ("swift", "interface Sink +swift { async take(data: DataRef): void; }", "Swift closures and async implementations of operations with buffers are not implemented: Sink"),
        ("swift", "record Snapshot { photo: DataRef; } interface Sink +swift { take(snapshot: Snapshot): void; }", "A Swift implementation receives a buffer only directly, and Sink nests one in another value"),
        ("swift", "interface Keeper +cpp { keep(data: optional<DataRef>): void; }", "Swift optionals, results and collections that hold a DataRef are not implemented"),
        ("objc", "interface Sink +objc { async take(data: DataRef): void; }", "Objective-C async implementations of operations with buffers are not implemented: Sink"),
        ("objc", "record Snapshot { photo: DataRef; } callback Visit(snapshot: Snapshot): void; interface Walker +cpp { walk(visit: Visit): void; }", "An Objective-C implementation receives a buffer only directly, and Visit nests one in another value"),
        ("objc", "record Snapshot { photo: DataRef; } interface Sink +objc { take(snapshot: Snapshot): void; }", "An Objective-C implementation receives a buffer only directly, and Sink nests one in another value"),
        ("objc", "interface Keeper +cpp { keep(data: list<DataRef>): void; }", "Objective-C optionals, results and collections that hold a DataRef are not implemented"),
        ("kotlin", "record Snapshot { photo: DataRef; } interface Sink +kotlin { take(snapshot: Snapshot): void; }", "A Kotlin implementation receives a buffer only directly, and Sink nests one in another value"),
        ("kotlin", "interface Loader +cpp { async load(data: DataRef): void; }", "Kotlin async operations with buffers are not implemented"),
        ("kotlin", "interface Keeper +cpp { keep(data: optional<DataRef>): void; }", "Kotlin optionals, results and collections that hold a DataRef are not implemented"),
    ],
)
def test_buffers_the_managed_target_cannot_carry_yet_fail_before_output(tmp_path, target, source, message):
    with pytest.raises(SemanticError, match=message):
        generate(tmp_path, target, source)

    assert not (tmp_path / target).exists()


def test_swift_references_an_async_interface_it_only_calls(tmp_path):
    swift = (generate(tmp_path, "swift", "interface Client +cpp { static create(): Client; async fetch(): int32; }") / "shop.swift").read_text(encoding="utf-8")
    assert "public static func create() throws -> Client {" in swift
    assert "public func fetch() async throws -> Swift.Int32 {" in swift
