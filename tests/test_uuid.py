from pathlib import Path

from native_headers import read_header

from polyglue.compiler import Compiler

EXAMPLE = Path(__file__).resolve().parents[1] / "examples/native-uuid/module.yaml"


def generate(tmp_path: Path, target: str) -> Path:
    bundle = tmp_path / target
    Compiler.from_file(EXAMPLE).generate(target, bundle)
    return bundle


def test_c_and_cpp_carry_a_uuid_as_sixteen_network_order_bytes(tmp_path):
    bundle = generate(tmp_path, "cpp")
    header = read_header(bundle / "ledger.h")
    cpp = read_header(bundle / "ledger.hpp")

    assert "#include <polyglue/uuid.h>" in header
    assert "    polyglue_status (POLYGLUE_CALL *echo)(void *cookie, polyglue_uuid id, polyglue_uuid *result, polyglue_error_details **details);" in header
    assert "    return memcmp(first.bytes, second.bytes, sizeof(first.bytes));" in header
    assert "virtual ::polyglue::Uuid echo(::polyglue::Uuid id) = 0;" in cpp
    assert "::std::set<::polyglue::Uuid> tags;" in cpp
    assert "::polyglue::detail::UuidAbi::fromNative(" in cpp
    assert "::polyglue::detail::UuidAbi::toNative(" in cpp


def test_managed_bridges_carry_a_uuid_as_two_words(tmp_path):
    kotlin = generate(tmp_path, "kotlin")
    dart = generate(tmp_path, "dart")
    wasm = generate(tmp_path, "wasm")
    kotlin_sources = "".join(read_header(path) for path in sorted((kotlin / "kotlin").rglob("*.kt")))
    dart_sources = "".join(read_header(path) for path in sorted((dart / "dart/lib").rglob("*.dart")))
    js = read_header(wasm / "ledger.mjs")
    types = read_header(wasm / "ledger.d.mts")

    for glue in (read_header(kotlin / "ledger-kotlin.cpp"), read_header(dart / "ledger-dart.cpp"), read_header(wasm / "ledger-wasm.cpp")):
        assert "#include <polyglue/uuid-abi.hpp>" in glue
        assert "polyglue::detail::UuidAbi::fromWords(" in glue
        assert "polyglue::detail::UuidAbi::high(" in glue and "polyglue::detail::UuidAbi::low(" in glue

    assert "override fun `echo`(`id`: java.util.UUID): java.util.UUID {" in kotlin_sources
    assert "java.util.UUID(polyglueResult[0], polyglueResult[0 + 1])" in kotlin_sources
    assert "polyglueUuid -> output[0] = polyglueUuid.mostSignificantBits; output[0 + 1] = polyglueUuid.leastSignificantBits" in kotlin_sources
    assert "PolyGlueUuid echo(PolyGlueUuid id);" in dart_sources
    assert "PolyGlueUuid.decode(output[0], output[0 + 1])" in dart_sources
    assert "import 'package:polyglue_support/polyglue_uuid.dart';" in dart_sources
    assert "export 'package:polyglue_support/polyglue_uuid.dart';" in read_header(dart / "dart/lib/ledger.dart")
    assert "decodeUuid, encodeFloat, encodeUuid" in js and ", requireUuid }" in js
    assert "{ const polyglueUuid = encodeUuid(polyglueArg1); input[0] = polyglueUuid[0]; input[0 + 1] = polyglueUuid[1]; }" in js
    assert "echo(id: string): string;" in types


def test_apple_targets_map_a_uuid_to_foundation(tmp_path):
    swift = read_header(generate(tmp_path, "swift") / "ledger.swift")
    objc = generate(tmp_path, "objc")
    objc_sources = "".join(read_header(path) for path in sorted((objc / "objc").glob("*")) if path.is_file())

    assert "    func echo(id: Foundation.UUID) throws -> Foundation.UUID\n" in swift
    assert "polyglue_uuid(bytes: " in swift
    assert "Foundation.UUID(uuid: " in swift
    assert "var result = polyglue_uuid()" in swift
    assert "(nullable NSUUID *)echo:(NSUUID *)arg1 error:" in objc_sources
    assert "polyglue::ObjcValues::uuid(" in objc_sources
    assert "capture.requireObject(value, [NSUUID class]);" in objc_sources


def test_a_bundle_without_uuid_imports_no_uuid_helpers(tmp_path):
    other = Path(__file__).resolve().parents[1] / "examples/wasm/fixture.yaml"
    bundle = tmp_path / "plain"
    Compiler.from_file(other).generate("wasm", bundle)

    assert "Uuid" not in read_header(bundle / "arithmetic.mjs")
