import json

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def test_swift_consumers_share_the_c_contract_and_emit_native_types(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    (tmp_path / "widget.idl").write_text("module widgets; record Part { id: uint64; } record Widget { part: Part; let: int16; } interface Store { load(input: Widget, count: int32): Widget; reset(): void; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    swift = tmp_path / "swift"
    native = tmp_path / "native"

    assert compiler.generate("swift", swift) == ("polyglue-native.h", "polyglue-native.swift", "native-abi/module.modulemap")
    compiler.generate("c", native)

    assert (swift / "polyglue-native.h").read_bytes() == (native / "polyglue-native.h").read_bytes()
    source = (swift / "polyglue-native.swift").read_text(encoding="utf-8")
    assert "public protocol Store: AnyObject" in source
    assert "func load(input: Widget, count: Swift.Int32) throws -> Widget" in source
    assert "public let `let`: Swift.Int16" in source
    assert "public init(part _pgField1: Part, `let` _pgField2: Swift.Int16)" in source
    assert "public let id: Swift.UInt64" in source
    assert "provider: any Store & Swift.Sendable" in source
    assert "struct Part" in source and source.index("struct Part") < source.index("struct Widget")
    assert "module PolyGlueNativeABI" in (swift / "native-abi/module.modulemap").read_text(encoding="utf-8")

    manifest = json.loads((swift / "polyglue-manifest.json").read_text(encoding="utf-8"))
    assert "support/swift/PolyGlueProviderStorage.swift" in manifest["files"]
    assert not (native / "support/swift").exists()


def test_rejects_a_swift_type_that_collides_with_support_namespace(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: widgets}\nsources: [widget.idl]\n", encoding="utf-8")
    (tmp_path / "widget.idl").write_text("module widgets; record PolyGlueProvider { id: uint64; }", encoding="utf-8")
    compiler = Compiler.from_file(config)
    output = tmp_path / "swift"

    with pytest.raises(SemanticError, match="Swift type conflicts") as raised:
        compiler.generate("swift", output)

    assert raised.value.code == "SWIFT_NAME_COLLISION"
    assert not output.exists()
