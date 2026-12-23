import pytest

from polyglue.compiler import Compiler

OWNERS = """
interface Pen { write(text: string): void; }
record Desk { pen: Pen; label: string; photo: optional<DataRef>; }
variant Drawer { Empty; Locked: string; Held: Desk; Many: list<Pen>; }
interface Office +cpp +java +kotlin {
    desks(): list<Desk>;
    pens(): map<string, Pen>;
    borrow(): Result<Pen, string>;
    later(): Pen;
    glance(): list<WeakRef<Pen>>;
    names(): list<string>;
    async open(): Drawer;
    moves(): Stream<Desk>;
}
"""


def generate(tmp_path, target: str, source: str):
    (tmp_path / "module.yaml").write_text("module: {name: office}\nsources: [office.idl]\ntargets: {java: {}, kotlin: {}}\n" if target == "both" else "module: {name: office}\nsources: [office.idl]\n", encoding="utf-8")
    (tmp_path / "office.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / target)
    return lambda name: (tmp_path / target / target / "office" / name).read_text(encoding="utf-8")


# A converter, a missing value or a text that is not UTF-8 can fail a composite result half way, so the exchange takes every owner token first and releases those nothing took over.
def test_java_exchanges_hold_the_owners_of_composite_results(tmp_path):
    read = generate(tmp_path, "java", OWNERS)
    office, codecs, streams = read("OfficeBinding.java"), read("PolyGlueCodecs.java"), read("PolyGlueStreams.java")

    desk = "PolyGlueCodecs.expectDesk(polyglueWords0, 0, polyglueBytes0, polyglueExchange);"
    assert f"return polyglueExchange.adopt(() -> {{ polyglueExchange.expectElements(polyglueResultBytes, 0, 10, new int[] {{4}}, (polyglueWords0, polyglueBytes0) -> {{ {desk} }}); }}, () -> " in office
    assert "polyglueExchange.expectElements(polyglueResultBytes, 0, 5, new int[] {0}, (polyglueWords0, polyglueBytes0) -> { polyglueExchange.expectProvider(polyglueWords0, 1); });" in office
    assert "adopt(() -> { if (polyglueResult[0] == 0L) { polyglueExchange.expectProvider(polyglueResult, 0 + 1); } }, () -> " in office
    assert "polyglueExchange.expectWeak(polyglueWords0, 0);" in office
    assert "return PenBinding.read(polyglueResult, 0, polyglueExchange);" in office
    assert "adopt(() -> { PolyGlueCodecs.expectDrawer(polyglueResult, 0, polyglueResultBytes, polyglueExchange); }, () -> " in office
    assert "polyglueProvided.encode(() -> polyglueOutputBytes[0] = PolyGlueCodecs." in office
    assert "polyglueExchange.adopt(() -> { PolyGlueCodecs.expectDesk(words, 0, bytes, polyglueExchange); }, () -> PolyGlueCodecs.readDesk(words, 0, bytes, polyglueExchange))" in streams

    assert "        polyglueExchange.expectProvider(words, offset + 0);\n        if (words[offset + 5] == 1L) { polyglueExchange.expectData(words, offset + 5 + 1); }\n" in codecs
    assert "        if (words[offset] == 2L) { PolyGlueCodecs.expectDesk(words, offset + 1, references, polyglueExchange); }\n        if (words[offset] == 3L) {" in codecs


def test_kotlin_exchanges_hold_the_owners_of_composite_results(tmp_path):
    read = generate(tmp_path, "kotlin", OWNERS)
    office, streams = read("OfficeBinding.kt"), read("polyglue-streams.kt")

    assert "return polyglueExchange.adopt({ polyglueExchange.expectElements(polyglueResultBytes, 0, 10, kotlin.intArrayOf(4), { polyglueWords0, polyglueBytes0 -> polyglueExpectDesk(polyglueWords0, 0, polyglueBytes0, polyglueExchange) }) }, { " in office
    assert "{ polyglueWords0, _ -> polyglueExchange.expectProvider(polyglueWords0, 1) }" in office
    assert "return PenBinding.read(polyglueResult, 0, polyglueExchange)" in office
    assert "polyglueProvided.encode { resultBytes[0] = polyglueWrite_" in office
    assert "polyglueExchange.adopt({ polyglueExpectDesk(words, 0, bytes, polyglueExchange) }, { polyglueReadDesk(words, 0, bytes, polyglueExchange) })" in streams
    assert "    polyglueExchange.expectProvider(words, offset + 0)\n    if (words[offset + 5] == 1L) { polyglueExchange.expectData(words, offset + 5 + 1) }\n" in read("Desk.kt")
    assert "    if (words[offset] == 2L) { polyglueExpectDesk(words, offset + 1, references, polyglueExchange) }\n" in read("Drawer.kt")

    # Each call has its own exchange, so a failed encoding never releases what another call transferred.
    invoked = office[office.index("PolyGlueCallback { operation") :]
    assert "val polyglueProvided = polyglue.support.PolyGlueExchange.implementation()" in invoked
    assert "polyglueProvided" not in office[: office.index("PolyGlueCallback { operation")]


def test_kotlin_calls_the_java_expectations_of_shared_models(tmp_path):
    (tmp_path / "module.yaml").write_text("module: {name: office}\nsources: [office.idl]\ntargets: {java: {}, kotlin: {package: office.kotlin}}\n", encoding="utf-8")
    (tmp_path / "office.idl").write_text(OWNERS, encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("kotlin", tmp_path / "out")
    office = (tmp_path / "out/kotlin/office/kotlin/OfficeBinding.kt").read_text(encoding="utf-8")

    assert "`office`.PolyGlueCodecs.expectDrawer(polyglueResult, 0, polyglueResultBytes, polyglueExchange)" in office


# A record keeps its own copy of every container and array, at any depth, and still offers what a data class does.
def test_kotlin_records_and_variants_snapshot_nested_values(tmp_path):
    source = "record Item { size: int32; } record Album { rating: optional<float32>; pictures: map<string, bytes>; items: list<Item>; cover: optional<bytes>; } variant Page { Blank; Pictures: map<string, bytes>; Item: Item; } interface Shelf +cpp { put(album: Album): Page; }"
    read = generate(tmp_path, "kotlin", source)
    album, page = read("Album.kt"), read("Page.kt")

    assert "import polyglue.support.kotlin.ValueSnapshot as PolyGlueSnapshot\n\npublic class Album(\n    val `rating`" in album
    assert "    private val `storedPictures` = PolyGlueSnapshot.copy(`pictures`)\n" in album and "        get() = PolyGlueSnapshot.copy(`storedPictures`)\n" in album
    assert "    public val `items`: kotlin.collections.List<Item> = PolyGlueSnapshot.copy(`items`)\n" in album
    assert "other is `Album` && `rating`?.toBits() == other.`rating`?.toBits() && PolyGlueSnapshot.same(`storedPictures`, other.`storedPictures`) && " in album
    assert "public operator fun component2(): kotlin.collections.Map<kotlin.String, kotlin.ByteArray> = `pictures`" in album and "public fun copy(`rating`: kotlin.Float? = this.`rating`, " in album
    assert 'pictures=${`storedPictures`}, items=${`items`}, cover=${`storedCover`?.contentToString()})"' in album
    assert "public data class Item(" in read("Item.kt")
    assert "    public class `Pictures`(value: kotlin.collections.Map<kotlin.String, kotlin.ByteArray>) : Page() {" in page


# The case classes of a variant are nested in it, so a case named like its payload type hides that type.
def test_variant_cases_can_have_the_name_of_their_payload_type(tmp_path):
    source = "record Circle { radius: int32; } enum String { Thin = 0, } variant Shape { Circle: Circle; String: string; Line: String; } interface Pad +cpp { echo(shape: Shape): Shape; }"
    java = generate(tmp_path, "java", source)("Shape.java")
    kotlin = generate(tmp_path, "kotlin", source)("Shape.kt")

    assert "private final office.Circle storedValue;" in java and "public Circle(office.Circle value) {" in java
    assert "private final java.lang.String storedValue;" in java and "private final office.String storedValue;" in java
    assert "public java.lang.String toString() {" in java and "@Override" not in java
    assert "public data class `Circle`(val value: `office`.Circle) : Shape()" in kotlin


# Generated expressions name packages, so a parameter called like one gets a private name in the binding and keeps its own name in the public interface.
@pytest.mark.parametrize(("target", "suffix", "hidden"), [("java", "java", "polygluePolyglue"), ("kotlin", "kt", "polyglueKotlin")])
def test_parameters_never_hide_the_packages_of_generated_code(tmp_path, target, suffix, hidden):
    read = generate(tmp_path, target, "interface Pen +cpp { write(java: string, polyglue: int32, kotlin: bool, owner: WeakRef<Pen>): WeakRef<Pen>; }")
    source, declaration = read(f"PenBinding.{suffix}"), read(f"Pen.{suffix}")

    assert "polyglueJava" in source and hidden in source
    assert "polyglueJava" not in declaration
    assert "polyglueOwner -> PenBinding." in source and "owner -> PenBinding." not in source.replace("polyglueOwner -> PenBinding.", "")


def test_record_fields_never_hide_the_packages_of_generated_code(tmp_path):
    source = 'record Kit { java: string = "17"; polyglue: list<int32> = [1]; kotlin: float32 = 1.5; tags: list<string> = ["a"]; } interface Shelf +cpp { put(kit: Kit): Kit; }'
    java = generate(tmp_path, "java", source)("Kit.java")
    kotlin = generate(tmp_path, "kotlin", source)("Kit.kt")

    assert "public Kit(java.lang.String polyglueJava, java.util.List<java.lang.Integer> polygluePolyglue, float kotlin, java.util.List<java.lang.String> tags) {" in java
    assert 'storedJava = java.util.Objects.requireNonNull(polyglueJava, "java");' in java and "public java.lang.String java() {" in java
    assert "`kotlin`: kotlin.Float = Float.fromBits(" in kotlin and "`tags`: kotlin.collections.List<kotlin.String> = listOf(" in kotlin


def test_every_failure_of_an_async_implementation_carries_its_details(tmp_path):
    generate(tmp_path, "java", "interface Runner +java { async run(step: int32): date; }")
    glue = next((tmp_path / "java").glob("*-java.cpp")).read_text(encoding="utf-8")
    finish = glue.split("static void finish_")[1].split("\n}\n")[0]

    assert '&completion, &execution, &details, "office.Runner.run");' in glue
    assert 'polyglue::jni::Errors::publish(env, failure, terminal, &details, "office.Runner.run");' in finish
    assert 'polyglue::jni::Errors::describe(valid, "office.Runner.run", ' in finish and "_fail(completion" not in finish
