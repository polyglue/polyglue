import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

VALUES = """
/// A shade.
enum Shade { Light = 0, Dark = -1, }
flags Access { Read = 1, Audit = 2147483648, }
record Inner { label: string; }
/// A member.
@deprecated("Use Person")
record Member {
    id: uuid;
    name: string;
    avatar: bytes;
    tiny: uint8;
    small: uint16;
    medium: uint32;
    large: uint64;
    level: int8;
    rank: int16;
    count: int32;
    total: int64;
    rating: float32;
    score: float64;
    shade: Shade;
    access: Access;
    joined: date;
    seen: timestamp;
    session: duration;
    nickname: optional<string>;
    picture: optional<bytes>;
    cap: optional<uint64>;
    weight: optional<float32>;
    inner: Inner;
    active: bool;
}
interface Notifier +cpp +java { deliver(message: string): int32; }
interface Ledger +cpp {
    static create(owner: string): Ledger;
    save(member: Member): Member;
    find(name: string): optional<Member>;
    announce(notifier: Notifier, message: string): int32;
    relay(notifier: Notifier): Notifier;
    nothing(): void;
}
interface Bank +cpp { async total(first: int64): int64; async rest(): void; }
interface Clock +java { now(): timestamp; async later(by: duration): timestamp; async pause(): void; tick(): void; }
interface Checks +cpp { static verify(): void; }
"""


def generate(tmp_path, source: str, targets: str = "java: {package: app.ledger}", target: str = "java"):
    tmp_path.mkdir(parents=True, exist_ok=True)
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: ledger}}\nsources: [ledger.idl]\ntargets:\n  cpp: {{}}\n  {targets}\n", encoding="utf-8")
    (tmp_path / "ledger.idl").write_text(source, encoding="utf-8")
    output = tmp_path / target
    paths = Compiler.from_file(config).generate(target, output)
    return output, paths


def test_java_generates_models_interfaces_bindings_and_shares_the_jni_glue(tmp_path):
    output, paths = generate(tmp_path, VALUES)
    package = output / "java/app/ledger"

    names = ("Shade", "Access", "Inner", "Member", "PolyGlueCodecs", "Notifier", "NotifierBinding", "Ledger", "LedgerBinding", "Bank", "BankBinding", "Clock", "ClockBinding", "Checks", "ChecksBinding")
    assert {f"java/app/ledger/{name}.java" for name in names} <= set(paths)
    assert "ledger-java.cpp" in paths
    assert (output / "support/jvm/polyglue/support/ServiceRegistry.java").is_file()
    assert (output / "support/java/polyglue/support/FutureConsumer.java").is_file()
    assert (output / "support/jni/owner.cpp").is_file()
    assert not (output / "support/kotlin").exists()

    member = (package / "Member.java").read_text(encoding="utf-8")
    assert "@java.lang.Deprecated\npublic final class Member {" in member
    assert " * @deprecated Use Person" in member
    assert "private final short storedTiny;" in member and "private final java.math.BigInteger storedLarge;" in member
    assert 'storedAvatar = java.util.Objects.requireNonNull(avatar, "avatar").clone();' in member
    assert "storedPicture = picture == null ? null : picture.clone();" in member
    assert 'storedName = java.util.Objects.requireNonNull(name, "name");' in member
    assert "storedCount = count;" in member
    assert "java.lang.Float.floatToIntBits(storedRating) == java.lang.Float.floatToIntBits(that.storedRating)" in member
    assert "java.lang.Double.doubleToLongBits(storedScore) == java.lang.Double.doubleToLongBits(that.storedScore)" in member
    assert "java.util.Arrays.equals(storedAvatar, that.storedAvatar)" in member
    assert "storedActive == that.storedActive" in member

    codecs = (package / "PolyGlueCodecs.java").read_text(encoding="utf-8")
    assert "(short) (words[offset + 4] & 0xFFL)" in codecs
    assert "(int) (words[offset + 5] & 0xFFFFL)" in codecs
    assert ", words[offset + 6] & 0xFFFFFFFFL," in codecs
    assert "polyglue.support.Values.decodeUnsigned64(words[offset + 7])" in codecs
    assert "(byte) words[offset + 8]" in codecs and "(int) words[offset + 10], words[offset + 11]," in codecs
    assert "Shade.fromRawValue((int) words[offset + 14])" in codecs and "Access.fromBits((int) words[offset + 15])" in codecs
    assert "words[offset + 4] = polyglue.support.Values.encodeUnsigned(value.tiny(), 0xFFL);" in codecs
    assert "words[offset + 7] = polyglue.support.Values.encodeUnsigned64(value.large());" in codecs
    assert "words[offset + 12] = java.lang.Float.floatToRawIntBits(value.rating()) & 0xFFFFFFFFL;" in codecs
    assert "words[offset + 14] = polyglue.support.Values.require(value.shade()).rawValue() & 0xFFFFFFFFL;" in codecs
    assert "polyglue.support.Values.writeUuid(value.id(), words, offset + 0);" in codecs
    assert "references[offset + 3] = polyglue.support.Values.encodeBytes(value.avatar());" in codecs
    assert "static java.lang.Float readLedgerOptionalFloat32(long[] words, int offset)" in codecs

    flags = (package / "Access.java").read_text(encoding="utf-8")
    assert "public static final Access AUDIT = new Access((int) 2147483648L);" in flags
    assert "            case -1:\n                return DARK;" in (package / "Shade.java").read_text(encoding="utf-8")

    ledger = (package / "Ledger.java").read_text(encoding="utf-8")
    assert "@polyglue.support.PolyGlueService(LedgerBinding.class)\npublic abstract class Ledger {" in ledger
    assert "    public static Ledger create(java.lang.String owner) {\n        return LedgerBinding.create(owner);" in ledger
    assert "public abstract void nothing();" in ledger
    assert "public interface Notifier {" in (package / "Notifier.java").read_text(encoding="utf-8")
    assert "java.util.concurrent.CompletableFuture<java.lang.Void> rest();" in (package / "Bank.java").read_text(encoding="utf-8")
    assert "public final class Checks {\n    private Checks() {}" in (package / "Checks.java").read_text(encoding="utf-8")

    binding = (package / "LedgerBinding.java").read_text(encoding="utf-8")
    assert "static final class PolyGlueProxy extends Ledger implements polyglue.support.PolyGlueReference {" in binding
    assert "throw new polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.UnsupportedCapability);" in binding
    assert "polyglue.support.PolyGlueExchange polyglueExchange = polyglue.support.PolyGlueExchange.caller();" in binding
    assert "private static native int nativeStatic(int operation" in binding
    assert "private static native int nativeBind" not in binding

    clock = (package / "ClockBinding.java").read_text(encoding="utf-8")
    assert "return polyglue.support.FutureProvider.dispatch(polyglueExecution, () -> polyglueProvider.later(by), polyglueValue -> {" in clock
    assert "private static native void nativeFinish(" in clock

    bank = (package / "BankBinding.java").read_text(encoding="utf-8")
    assert "return polyglue.support.FutureConsumer.start(storedContext, null, (polyglueResult, polyglueResultBytes) -> null," in bank

    glue = (output / "ledger-java.cpp").read_text(encoding="utf-8")
    assert "Java_app_ledger_ClockBinding_nativeBind" in glue
    assert "Java_app_ledger_LedgerBinding_nativeBind" not in glue


def test_kotlin_takes_the_java_package_plus_kotlin_when_a_module_declares_both(tmp_path):
    source = "interface Point +cpp { x(): int32; }"
    output, _ = generate(tmp_path, source, "java: {package: app.ledger}\n  kotlin: {}", "kotlin")
    assert (output / "kotlin/app/ledger/kotlin/Point.kt").is_file()

    default, _ = generate(tmp_path / "derived", source, "java: {}\n  kotlin: {}", "kotlin")
    assert (default / "kotlin/ledger/kotlin/Point.kt").is_file()

    chosen, _ = generate(tmp_path / "chosen", source, "java: {}\n  kotlin: {package: app.kotlin.points}", "kotlin")
    assert (chosen / "kotlin/app/kotlin/points/Point.kt").is_file()

    alone, _ = generate(tmp_path / "alone", source, "kotlin: {}", "kotlin")
    assert (alone / "kotlin/ledger/Point.kt").is_file()


# Java names a generic instance after its specialize name, and the Kotlin bindings of the same module use that class and its codecs.
def test_kotlin_uses_the_java_names_of_generic_instances(tmp_path):
    source = "record Page<T> { items: list<T>; } specialize Page<int32> as Numbers; interface Store +cpp { load(page: Page<string>): Numbers; save(numbers: Numbers): Page<string>; }"
    output, _ = generate(tmp_path, source, "java: {package: app.ledger}\n  kotlin: {}", "kotlin")
    store = (output / "kotlin/app/ledger/kotlin/Store.kt").read_text(encoding="utf-8")
    binding = (output / "kotlin/app/ledger/kotlin/StoreBinding.kt").read_text(encoding="utf-8")

    assert "`load`(`page`: `app`.`ledger`.PageString): `app`.`ledger`.Numbers" in store
    assert "PolyGlueCodecs.readNumbers(" in binding and "PolyGlueCodecs.writeNumbers(" in binding and "PolyGlueCodecs.readPageString(" in binding
    assert "PageInt32" not in store + binding


@pytest.mark.parametrize(("source", "message"), [("record Box<T> { value: T; } specialize Box<int32> as IntBox; specialize Box<int32> as Count;", "IntBox and Count cannot name the same instance")])
def test_java_rejects_declarations_it_does_not_generate_yet(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message) as error:
        generate(tmp_path, source)

    assert error.value.code == "NATIVE_UNSUPPORTED"


# An importing module names the declarations of a dependency by their Java package, its codecs read the dependency's records under their C names, and it reaches the dependency's public bindings for references.
def test_java_generates_imports(tmp_path):
    (tmp_path / "domain").mkdir()
    (tmp_path / "domain/module.yaml").write_text("module: {name: domain}\nsources: [domain.idl]\ntargets:\n  java: {package: com.example.domain, include_prefix: app/domain}\n", encoding="utf-8")
    (tmp_path / "domain/domain.idl").write_text("record Point { x: int32; } enum Side { Left = 0, Right = 1, } interface Ruler { measure(point: Point): int32; }", encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: app}\nsources: [app.idl]\ndependencies:\n  domain: {path: domain/module.yaml}\ntargets:\n  java: {package: com.example.app}\n", encoding="utf-8")
    (tmp_path / "app.idl").write_text("import domain.{Point, Side, Ruler}; record Line { start: Point; sides: list<Side>; } interface Board +cpp { draw(line: Line, ruler: Ruler): Line; }", encoding="utf-8")

    Compiler.from_file(config).generate("java", tmp_path / "java")
    Compiler.from_file(tmp_path / "domain/module.yaml").generate("java", tmp_path / "domain-java")
    line = (tmp_path / "java/java/com/example/app/Line.java").read_text(encoding="utf-8")
    codecs = (tmp_path / "java/java/com/example/app/PolyGlueCodecs.java").read_text(encoding="utf-8")
    board = (tmp_path / "java/java/com/example/app/BoardBinding.java").read_text(encoding="utf-8")
    ruler = (tmp_path / "domain-java/java/com/example/domain/RulerBinding.java").read_text(encoding="utf-8")

    assert "com.example.domain.Point start" in line and "java.util.List<com.example.domain.Side> sides" in line
    assert "static com.example.domain.Point readDomainPoint(long[] words, int offset)" in codecs and "PolyGlueCodecs.readDomainPoint(words, offset + 0)" in codecs and "com.example.domain.Side.fromRawValue(buffer.getInt())" in codecs
    assert "com.example.domain.RulerBinding.write(ruler, polyglueExchange)" in board
    assert "public final class RulerBinding implements polyglue.support.ServiceBinding<Ruler>" in ruler and "public static long[] write(Ruler value, polyglue.support.PolyGlueExchange exchange)" in ruler


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("enum Mode { Ready = 0, } record Mode2 { x: int32; } interface Store +cpp { equals(other: int32): bool; }", "java.lang.Object member or release: equals"),
        ('record Point { x: int32; } interface Store +cpp { move(@java.name("default") to: int32): void; }', "Java identifier is a keyword: default"),
        ('enum Mode { @java.name("new") Ready = 0, }', "Java identifier is a keyword: new"),
        ('@java.name("PolyGlueCodecs") record Point { x: int32; }', "Java type name is already used: PolyGlueCodecs"),
        ("record Point { hash_code: int32; }", "Java accessor conflicts with a java.lang.Object member: Point.hashCode"),
        ("variant Shape { Shape: int32; Empty; }", "Java variant case has the name of its variant: Shape"),
        ('@java.name("class") record Point { x: int32; }', "Java type name is already used: class"),
    ],
)
def test_java_rejects_names_it_cannot_emit(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message) as error:
        generate(tmp_path, source)

    assert error.value.code == "JAVA_NAME_COLLISION"


def test_java_generates_a_module_without_records(tmp_path):
    _, paths = generate(tmp_path, "interface Store +cpp { static open(): Store; size(): int32; }")
    assert "java/app/ledger/PolyGlueCodecs.java" not in paths and "java/app/ledger/StoreBinding.java" in paths


def test_java_type_names_may_reuse_kotlin_support_and_registry_names(tmp_path):
    _, paths = generate(tmp_path, "record PolyGlueRuntimeError { x: int32; } record StoreRegistry { y: int32; } interface Store +cpp { run(): void; }")
    assert "java/app/ledger/PolyGlueRuntimeError.java" in paths and "java/app/ledger/StoreRegistry.java" in paths


# A scalar array is a Java array and a list is an unmodifiable java.util.List, and a record keeps its own copies of both. Unsigned elements widen and are checked against their range.
def test_java_generates_arrays_and_lists(tmp_path):
    source = "enum Tier { Basic = 0, } flags Access { Read = 1, } record Point { x: float32; } record Batch { points: list<Point>; grid: list<list<int32>>; rights: list<Access>; marks: optional<list<int16>>; picture: optional<array<int8>>; switches: array<bool>; samples: array<int32>; counters: array<uint32>; totals: list<uint64>; tiers: list<Tier>; labels: list<string>; blobs: list<bytes>; } interface Store +cpp { load(names: list<string>): array<uint8>; }"
    output, _ = generate(tmp_path, source)
    batch = (output / "java/app/ledger/Batch.java").read_text(encoding="utf-8")
    codecs = (output / "java/app/ledger/PolyGlueCodecs.java").read_text(encoding="utf-8")
    binding = (output / "java/app/ledger/StoreBinding.java").read_text(encoding="utf-8")

    assert (
        "public Batch(java.util.List<Point> points, java.util.List<java.util.List<java.lang.Integer>> grid, java.util.List<Access> rights, java.util.List<java.lang.Short> marks, byte[] picture, boolean[] switches, int[] samples, long[] counters, java.util.List<java.math.BigInteger> totals, java.util.List<Tier> tiers, java.util.List<java.lang.String> labels, java.util.List<byte[]> blobs) {"
        in batch
    )
    assert 'storedSamples = java.util.Objects.requireNonNull(samples, "samples").clone();' in batch and "return storedSamples.clone();" in batch
    assert "storedBlobs = polyglue.support.ValueLists.copy(" in batch and "polyglue.support.ValueLists.same(storedBlobs, that.storedBlobs)" in batch
    assert "buffer.putInt((int) polyglue.support.Values.encodeUnsigned(item, 0xFFFFFFFFL));" in codecs and "items[index] = buffer.getInt() & 0xFFFFFFFFL;" in codecs
    assert "items.add(Tier.fromRawValue(buffer.getInt()));" in codecs and "if (item == null) {" in codecs
    assert "buffer.put((byte) (item ? 1 : 0));" in codecs and "items[index] = polyglue.support.Values.decodeBoolean(buffer.get());" in codecs
    assert "polyglue.support.RecordListWriter writer" in codecs and "items.add(Access.fromBits(buffer.getInt()));" in codecs
    assert "storedMarks = marks == null ? null : polyglue.support.ValueLists.copy(marks);" in batch and "return storedPicture == null ? null : storedPicture.clone();" in batch
    assert "polyglue.support.ValueLists.encodeTextList(" in binding and "PolyGlueCodecs.readLedgerArrayUint8(" in binding
    assert 'storedPoints = polyglue.support.ValueLists.copy(java.util.Objects.requireNonNull(points, "points"));' in batch and "return storedPoints;" in batch and "return polyglue.support.ValueLists.copy(storedBlobs);" in batch


# A set and a map cross as packed entries, and a repeated key from native code fails instead of replacing an entry. An optional map value may be null.
def test_java_generates_sets_and_maps(tmp_path):
    source = "enum Tier { Basic = 0, } record Stock { tags: set<string>; levels: map<uint16, optional<int64>>; pictures: map<Tier, list<bytes>>; } interface Store +cpp { load(ids: set<int64>): map<string, uint32>; }"
    output, _ = generate(tmp_path, source)
    stock = (output / "java/app/ledger/Stock.java").read_text(encoding="utf-8")
    codecs = (output / "java/app/ledger/PolyGlueCodecs.java").read_text(encoding="utf-8")

    assert "public Stock(java.util.Set<java.lang.String> tags, java.util.Map<java.lang.Integer, java.lang.Long> levels, java.util.Map<Tier, java.util.List<byte[]>> pictures) {" in stock
    assert "return storedTags;" in stock and "return polyglue.support.ValueLists.copy(storedPictures);" in stock
    assert "if (entry.getKey() == null) {" in codecs and "if (entry.getKey() == null || entry.getValue() == null) {" in codecs
    assert "if (entries.containsKey(key)) {" in codecs and "if (!items.add(" in codecs


# Constants are a final class of static fields, an array or bytes constant is a method that returns a new copy, and a record with defaults gains a constructor without the defaulted fields.
def test_java_generates_constants_and_field_defaults(tmp_path):
    source = 'enum Tier { Basic = 0, Gold = 1, } const LOWEST: int32 = -2147483648; const SMALL: optional<int16> = 7; const BIG: optional<uint64> = 5; const FLAGS: list<bool> = [true]; const RATES: array<float32> = [0.5]; const DAYS: list<uint32> = [1]; const SIGNATURE: bytes = [255]; const NAME: string = "é"; const MISSING: optional<string> = null; const RATIO: float64 = 1.5; const COUNT: int32 = 3; const TINY: list<int8> = [-1]; record Basket { owner: string; items: uint8 = 2; tier: optional<Tier> = Tier.Gold; }'
    output, _ = generate(tmp_path, source)
    constants = (output / "java/app/ledger/LedgerConstants.java").read_text(encoding="utf-8")
    basket = (output / "java/app/ledger/Basket.java").read_text(encoding="utf-8")

    assert "public static final int LOWEST = java.lang.Integer.MIN_VALUE;" in constants and "public static final java.lang.Short SMALL = (java.lang.Short) (short) 7;" in constants
    assert 'public static final java.math.BigInteger BIG = new java.math.BigInteger("5");' in constants and "java.util.List.of(true)" in constants and "java.util.List.of(1L)" in constants
    assert "public static float[] rates() {" in constants and "return new float[] {java.lang.Float.intBitsToFloat(0x3f000000)};" in constants and "return new byte[] {(byte) 255};" in constants
    assert 'public static final java.lang.String NAME = "\\u00e9";' in constants and "public static final java.lang.String MISSING = null;" in constants and "Double.longBitsToDouble(0x3ff8000000000000L)" in constants
    assert "public static final int COUNT = 3;" in constants and "java.util.List.of((java.lang.Byte) (byte) -1)" in constants
    assert "public Basket(java.lang.String owner) {" in basket and "this(owner, (short) 2, Tier.GOLD);" in basket


# A variant is an abstract sealed class with one nested final class per case, and a business result is the support PolyGlueResult in both call directions.
def test_java_generates_variants_and_results(tmp_path):
    source = "enum Fault { Missing = 0, } variant Shape { Dot; Size: float32; Name: optional<string>; Blob: bytes; } interface Store +cpp { load(shape: Shape): Result<Shape, Fault>; clear(): Result<void, string>; } interface Sink +java { take(id: int32): Result<int64, Fault>; }"
    output, _ = generate(tmp_path, source)
    shape = (output / "java/app/ledger/Shape.java").read_text(encoding="utf-8")
    codecs = (output / "java/app/ledger/PolyGlueCodecs.java").read_text(encoding="utf-8")
    sink = (output / "java/app/ledger/Sink.java").read_text(encoding="utf-8")

    assert "public abstract sealed class Shape {" in shape and "public static final Dot INSTANCE = new Dot();" in shape
    assert "return other instanceof Size that && java.lang.Float.floatToIntBits(storedValue) == java.lang.Float.floatToIntBits(that.storedValue);" in shape
    assert "storedValue = value;" in shape and "return storedValue.clone();" in shape
    assert "return Shape.Dot.INSTANCE;" in codecs and "if (value instanceof Shape.Blob item) {" in codecs
    assert "return polyglue.support.PolyGlueResult.success(null);" in codecs and "if (value instanceof polyglue.support.PolyGlueResult.Success) {" in codecs
    assert "polyglue.support.PolyGlueResult<java.lang.Long, Fault> take(int id);" in sink


# A callback is a functional interface. A Java lambda is lent to native code, and a received callback is a lease or, when retained, kept until the collector frees it. Generated locals never collide with argument names.
def test_java_generates_callbacks(tmp_path):
    source = 'callback Label(value: string): string; interface Packer +cpp { keep(@ownership("retained") label: Label): void; } interface Sorter +java { name(label: Label, input: string, provider: int32): string; async later(value: int32): int32; }'
    output, _ = generate(tmp_path, source)
    label = (output / "java/app/ledger/Label.java").read_text(encoding="utf-8")
    callback = (output / "java/app/ledger/LabelBinding.java").read_text(encoding="utf-8")
    sorter = (output / "java/app/ledger/SorterBinding.java").read_text(encoding="utf-8")
    packer = (output / "java/app/ledger/PackerBinding.java").read_text(encoding="utf-8")

    assert "@java.lang.FunctionalInterface\npublic interface Label {\n    java.lang.String invoke(java.lang.String value);" in label
    assert "final java.lang.String polyglueValue = polyglueProvider.invoke(value);" in callback and "static Label retain(long[] words, int offset) {" in callback
    assert "LabelBinding.lease(polyglueInput, 0)" in sorter and "polyglueProvider.name(label, input, provider)" in sorter
    assert "polyglue.support.Values.writeReference(LabelBinding.lend(label, polyglueExchange), polyglueInput, 0);" in packer


# A derived interface extends its base, a call-only one extends the base class, and a cast asks the provider whether it offers the derived interface. A Java object passed as its base binds through the most derived interface it implements, which its polyglueProvide default chooses, so a base of another module needs no list of descendants.
def test_java_generates_interface_inheritance(tmp_path):
    source = "interface Resident +cpp { name(): string; } interface Dog : Resident +cpp { bark(): string; } interface Visitor +java { nickname(): string; } interface Volunteer : Visitor +java { hours(): int32; }"
    output, _ = generate(tmp_path, source)
    dog = (output / "java/app/ledger/Dog.java").read_text(encoding="utf-8")
    volunteer = (output / "java/app/ledger/Volunteer.java").read_text(encoding="utf-8")
    dog_binding = (output / "java/app/ledger/DogBinding.java").read_text(encoding="utf-8")
    visitor_binding = (output / "java/app/ledger/VisitorBinding.java").read_text(encoding="utf-8")
    volunteer_binding = (output / "java/app/ledger/VolunteerBinding.java").read_text(encoding="utf-8")

    assert "public abstract class Dog extends Resident {" in dog and "public static Dog cast(Resident value) {" in dog and "release()" not in dog
    assert "public interface Volunteer extends Visitor, polyglue.support.PolyGlueInherited {" in volunteer and "static Volunteer cast(Visitor value) {" in volunteer
    assert "default void polyglueProvide(polyglue.support.PolyGlueBinding binding) {\n        VolunteerBinding.provide(this, binding);" in volunteer and "protected Dog() {}" in dog
    assert "int status = nativeSupports(borrowed);" in dog_binding and "public java.lang.String name() {" in dog_binding and "nativeInvoke(storedOwner.borrow(), 1, " in dog_binding
    assert "if (!(value instanceof polyglue.support.PolyGlueInherited inherited)) {\n            return bind(value, context);\n        }" in visitor_binding and "provide(value, polyglue.support.ServiceRegistry.host())" in visitor_binding
    assert "case 1: {\n                        final java.lang.String polyglueValue = polyglueProvider.nickname();" in volunteer_binding


# Java has no type aliases, so an instance with a specialize name is the class of that name, and an instance without one is named after its C name.
def test_java_names_generic_instances_after_their_specialize_names(tmp_path):
    source = "record Page<T> { items: list<T>; total: int32; } specialize Page<int32> as Numbers; interface Store +cpp { load(page: Page<string>): Numbers; }"
    output, _ = generate(tmp_path, source)
    binding = (output / "java/app/ledger/StoreBinding.java").read_text(encoding="utf-8")

    assert (output / "java/app/ledger/Numbers.java").is_file() and (output / "java/app/ledger/PageString.java").is_file() and not (output / "java/app/ledger/PageInt32.java").exists()
    assert "public Numbers load(PageString page) {" in binding


# A caller lends its token, which the exchange holds for the call, and an async call links the declared token to the source its future cancels. An implementation receives a lease.
def test_java_generates_cancellation_tokens(tmp_path):
    source = "interface Clinic +cpp { checkup(cancellation: CancellationToken): string; async treat(cancellation: CancellationToken): string; } interface Triage +java { assess(cancellation: CancellationToken): string; async watch(cancellation: CancellationToken): bool; }"
    output, _ = generate(tmp_path, source)
    clinic = (output / "java/app/ledger/ClinicBinding.java").read_text(encoding="utf-8")
    triage = (output / "java/app/ledger/TriageBinding.java").read_text(encoding="utf-8")

    assert "polyglueExchange.held().add(cancellation);" in clinic and "polyglue.support.Values.writeReference(polyglue.support.Values.require(cancellation).borrow(), polyglueInput, 0);" in clinic
    assert "return polyglue.support.FutureConsumer.start(storedContext, cancellation, (polyglueResult" in clinic
    assert "final polyglue.support.CancellationToken cancellation = polyglue.support.CancellationToken.lease(polyglueInput, 0);" in triage
    assert "final polyglue.support.CancellationToken cancellation = polyglue.support.CancellationToken.lease(polyglueInput, 0).retain();" in triage


# A stream result is a Flow.Publisher whose take function decodes each item, and the shared JNI glue copies text items from the event's view. A Java implementation returns a Flow.Publisher, which feeds a new native stream, and an async operation completes with a publisher.
def test_java_generates_stream_publishers(tmp_path):
    source = "record Walk { dog: string; } interface Kennel +cpp { walks(): Stream<Walk>; names(): Stream<string>; }"
    output, _ = generate(tmp_path, source)
    kennel = (output / "java/app/ledger/Kennel.java").read_text(encoding="utf-8")
    streams = (output / "java/app/ledger/PolyGlueStreams.java").read_text(encoding="utf-8")
    glue = (output / "ledger-java.cpp").read_text(encoding="utf-8")

    assert "java.util.concurrent.Flow.Publisher<Walk> walks();" in kennel and "java.util.concurrent.Flow.Publisher<java.lang.String> names();" in kennel
    assert "static java.util.concurrent.Flow.Publisher<java.lang.String> publisher1(long[] source) {" in streams and "private static native int nativeTake1(long[] subscription, int[] event, long[] words, byte[][] bytes);" in streams
    assert "outputValues.write(0, taken.value);" in glue

    implemented, _ = generate(tmp_path / "implemented", "record Walk { dog: string; } interface Breeder +java { litter(): Stream<Walk>; }")
    offers = (implemented / "java/app/ledger/PolyGlueStreams.java").read_text(encoding="utf-8")
    assert "polyglue.support.StreamSubscriber.produce(polyglueValue, PolyGlueStreams::offer0), polyglueOutput, 0);" in (implemented / "java/app/ledger/BreederBinding.java").read_text(encoding="utf-8")
    assert "static int offer0(long[] producer, Walk item) {" in offers and "private static native int nativeOffer0(long[] producer, long[] words, byte[][] bytes);" in offers

    later, _ = generate(tmp_path / "async", "interface Kennel +cpp { async later(): Stream<int32>; }")
    assert "java.util.concurrent.CompletableFuture<java.util.concurrent.Flow.Publisher<java.lang.Integer>> later();" in (later / "java/app/ledger/Kennel.java").read_text(encoding="utf-8")


# A caller lends a DataRef or view through its words and holds it for the call, a DataRef result is adopted, and a record's DataRef follows the exchange, so a Java implementation retains it.
def test_java_generates_buffers(tmp_path):
    source = "record Snapshot { photo: DataRef; } interface Darkroom +cpp { checksum(photo: DataView): uint32; kept(): DataRef; measure(snapshot: Snapshot): int64; }"
    output, _ = generate(tmp_path, source)
    darkroom = (output / "java/app/ledger/DarkroomBinding.java").read_text(encoding="utf-8")
    codecs = (output / "java/app/ledger/PolyGlueCodecs.java").read_text(encoding="utf-8")

    assert "polyglueExchange.held().add(photo);" in darkroom and "polyglue.support.Values.writeReference(polyglue.support.Values.require(photo).borrow(), polyglueInput, 0);" in darkroom
    assert "polyglue.support.PolyGlueData.adopt(" in darkroom and "polyglue.support.PolyGlueData.fromWords(words, offset + 0, polyglueExchange)" in codecs
    assert "System.arraycopy(polyglue.support.PolyGlueData.toWords(value.photo(), polyglueExchange), 0, words, offset + 0, 4);" in codecs

    implemented, _ = generate(tmp_path / "retoucher", "interface Retoucher +java { pin(photo: DataRef): void; print(size: int32): DataRef; }")
    retoucher = (implemented / "java/app/ledger/RetoucherBinding.java").read_text(encoding="utf-8")

    assert "final polyglue.support.PolyGlueData photo = polyglue.support.PolyGlueData.retained(polyglueInput, 0);" in retoucher
    assert "System.arraycopy(polyglue.support.Values.require(polyglueValue).transfer(), 0, polyglueOutput, 0, 4);" in retoucher

    nested, _ = generate(tmp_path / "implemented", "record Snapshot { photo: DataRef; } interface Darkroom +java { measure(snapshot: Snapshot): int64; }")
    assert "PolyGlueCodecs.readSnapshot(polyglueInput, 0, polyglueProvided)" in (nested / "java/app/ledger/DarkroomBinding.java").read_text(encoding="utf-8")
