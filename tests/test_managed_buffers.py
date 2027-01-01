from polyglue.compiler import Compiler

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
    swift = swift_text(generate(tmp_path, "swift", SOURCE))

    assert "public func process(width: Int32, data: Data) throws -> PolyGlueData {" in swift
    assert "public func processInPlace(data: inout Data) throws {" in swift
    assert "try Bridge.MutableBytes.lend(&data) { data in try Bridge.call {" in swift
    assert "Bridge.Bytes.write(data, memory)" in swift and "Bridge.call(Bridge.DataRef.self)" in swift
    assert "public var data: PolyGlueData" in swift


from swift_output import swift_text
