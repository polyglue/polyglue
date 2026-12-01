import pytest
from generated_files import body

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def module(tmp_path, source: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_kotlin_enum_and_flags_lists_validate_every_element(tmp_path):
    source = "enum Mode { Ready = 7, Busy = -3 } flags Access { Read = 1, Write = 2 } record Grants { modes: list<Mode>; access: list<Access>; } interface Service { run(input: list<Mode>, grants: Grants): list<Access>; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("kotlin", output)
    arrays = (output / "kotlin/polyglue/generated/demo/_polyglue-arrays.kt").read_text(encoding="utf-8")
    shim = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "internal fun polyglueWrite_polyglue_demo_list_enum_mode(value: kotlin.collections.List<Mode>, failure: kotlin.Int): kotlin.ByteArray" in arrays
    assert "buffer.putInt(item.rawValue)" in arrays
    assert "buffer.putInt(item.rawValue.toInt())" in arrays
    assert "Mode.fromRawValue(buffer.getInt())" in arrays
    assert "Access.fromBits(buffer.getInt().toUInt())" in arrays
    assert "references.readScalarArray<polyglue_demo_enum_mode>(offset + 0, POLYGLUE_LIST_I32" in shim


def test_kotlin_constants_are_immutable_and_exact(tmp_path):
    source = 'enum Mode { Ready = 7, Busy = -3 } public const Tiny: int8 = -128; public const Small: int16 = -32768; public const Least: int32 = -2147483648; public const Smallest: int64 = -9223372036854775808; public const Largest: int64 = 9223372036854775807; public const Huge: uint64 = 18446744073709551615; public const NegativeZero: float64 = -0.0; public const Ratio: float32 = 1.5; public const Greeting: string = "Olá $name"; public const Fallback: Mode = Mode.Busy; public const Names: list<string> = ["a", "b"]; public const Bytes: array<int8> = [-128, 127]; interface Service { run(): void; }'
    output = tmp_path / "bundle"
    paths = module(tmp_path, source).generate("kotlin", output)
    constants = (output / "kotlin/polyglue/generated/demo/polyglue-constants.kt").read_text(encoding="utf-8")

    assert "kotlin/polyglue/generated/demo/polyglue-constants.kt" in paths
    assert body(constants).startswith('@file:kotlin.jvm.JvmName("PolyGlueConstants")\n')
    assert "public val TINY: kotlin.Byte = kotlin.Byte.MIN_VALUE" in constants
    assert "public val SMALL: kotlin.Short = kotlin.Short.MIN_VALUE" in constants
    assert "public val LEAST: kotlin.Int = kotlin.Int.MIN_VALUE" in constants
    assert "public val SMALLEST: kotlin.Long = kotlin.Long.MIN_VALUE" in constants
    assert "public val LARGEST: kotlin.Long = 9223372036854775807L" in constants
    assert "public val HUGE: kotlin.ULong = 18446744073709551615uL" in constants
    assert "public val NEGATIVE_ZERO: kotlin.Double = kotlin.Double.fromBits(0x8000000000000000uL.toLong())" in constants
    assert "public val RATIO: kotlin.Float = kotlin.Float.fromBits(0x3fc00000u.toInt())" in constants
    assert '"\\u004f\\u006c\\u00e1\\u0020\\u0024\\u006e\\u0061\\u006d\\u0065"' in constants
    assert "public val FALLBACK: Mode = Mode.`Busy`" in constants
    assert "public val NAMES: kotlin.collections.List<kotlin.String> = java.util.Collections.unmodifiableList(kotlin.collections.listOf(" in constants
    assert "public val BYTES: kotlin.ByteArray\n    get() = kotlin.byteArrayOf(kotlin.Byte.MIN_VALUE, (127).toByte())" in constants


def test_kotlin_lists_of_records_references_and_optionals_cross_as_packed_bytes(tmp_path):
    source = "record Point { x: int32; y: int32; } record Tag { name: string; weight: optional<float64>; ratio: optional<float64>; } record Shape { label: string; first: Point; last: Point; points: list<Point>; tags: list<Tag>; } record Fault { code: int32; } interface Greeter +cpp { greet(name: string): string; } interface Service +cpp +kotlin { draw(shape: Shape): list<Tag>; greeters(count: int32): list<Greeter>; count(items: list<Greeter>): int32; nested(values: list<optional<int32>>): list<list<int32>>; checked(value: int32): Result<list<Point>, Fault>; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("kotlin", output)
    kotlin = output / "kotlin/polyglue/generated/demo"
    lists = (kotlin / "_polyglue-record-lists.kt").read_text(encoding="utf-8")
    shim = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "references[offset + 5] = polyglueWrite_polyglue_demo_list_value_point(value.`points`, failure)" in (kotlin / "Shape.kt").read_text(encoding="utf-8")
    assert "val writer = RecordListWriter(value.size, kotlin.intArrayOf(0))" in lists
    assert "items.add(polyglueReadTag(words, 0, bytes))" in lists
    assert "items.forEach { (it as? kotlin.AutoCloseable)?.close() }" in lists
    assert "        reader.words()\n        val bytes = reader.bytes()\n        items.add(polyglueRead_polyglue_demo_list_int32(bytes?.get(0)))" in lists
    assert "#include <polyglue/jni-record-lists.hpp>" in shim
    assert "class WordBridge {" in shim
    assert "polyglue_jni::RecordLists::read<polyglue_demo_value_tag>(references, index, snapshot, invalid, 5, slots.data(), slots.size(), read, value.items, value.count)" in shim
    assert "const auto kept = polyglue_provider_retain(value.items[at], &token);" in shim
    assert "polyglue_provider_release(value.items[index]);" in shim
    assert shim.count("RecordLists::write(") >= 2


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("record Point { x: int32; } interface Service { run(): list<list<Point>>; }", "Kotlin lists whose elements contain lists"),
        ("interface Greeter +cpp { greet(): string; } record Crew { members: list<Greeter>; } interface Desk +cpp { crew(): Crew; }", "Kotlin passes a list of interface references only"),
        ("interface Greeter +cpp { greet(): string; } record Badge { owner: Greeter; } interface Desk +cpp { badges(): list<Badge>; }", "Kotlin passes a list of interface references only"),
    ],
)
def test_kotlin_rejects_lists_it_cannot_release_or_unpack(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        module(tmp_path, source).validate("kotlin")
