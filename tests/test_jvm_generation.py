import json
import re

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SHOP = """
/// A size of a product.
enum Size { Small = 1, Large = 2 }
/// One product of the cart.
record Item { id: int64; name: string; size: Size; price: optional<float64>; tags: list<string>; }
/// Called when the cart changes.
callback Changed(item: Item): void;
/// The cart of a customer.
interface Cart +cpp {
    static create(): Cart;
    /// Adds an item and returns the new count.
    add(item: Item): int32;
    find(name: string): optional<Item>;
    async checkout(coupon: optional<string>): string;
    watch(changed: Changed): void;
}
"""


def generate(tmp_path, source: str, *languages: str, settings: str = "", name: str = "shop") -> dict[str, str]:
    targets = "\n  ".join(f"{language}: {{{settings}}}" for language in languages)
    (tmp_path / "module.yaml").write_text(f"module: {{name: {name}}}\nsources: [module.idl]\ntargets:\n  cpp: {{}}\n  {targets}\n", encoding="utf-8")
    (tmp_path / "module.idl").write_text(source, encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "module.yaml")
    files = {}

    for language in languages:
        output = tmp_path / language
        compiler.generate(language, output)
        files |= {path.relative_to(output).as_posix(): path.read_text(encoding="utf-8").split("\n\n", 1)[1] for path in output.rglob("*") if path.is_file() and path.suffix in {".kt", ".java", ".cpp", ".hpp"}}

    return files


def refused(tmp_path, source: str, language: str, settings: str = "") -> str:
    with pytest.raises(SemanticError) as error:
        generate(tmp_path, source, language, settings=settings)

    return error.value.code


# A file holds a type and the class that connects it to native code, which nothing outside the file can name.
def test_a_kotlin_file_holds_a_type_and_its_private_proxy(tmp_path):
    files = generate(tmp_path, SHOP, "kotlin")

    assert files["kotlin/shop/Item.kt"] == "package shop\n\n/** One product of the cart. */\ndata class Item(\n    val id: Long,\n    val name: String,\n    val size: Size,\n    val price: Double? = null,\n    val tags: List<String>,\n)\n"
    assert files["kotlin/shop/Size.kt"] == "package shop\n\n/** A size of a product. */\nenum class Size(val rawValue: Int) {\n    SMALL(1),\n    LARGE(2),\n}\n"
    assert files["kotlin/shop/Changed.kt"] == "package shop\n\nimport polyglue.support.NativeObject\n\n/** Called when the cart changes. */\ntypealias Changed = (item: Item) -> Unit\n\nprivate class ChangedProxy(address: Long) : NativeObject(address), (Item) -> Unit {\n    external override fun invoke(item: Item)\n}\n"
    assert files["kotlin/shop/Cart.kt"].startswith(
        "package shop\n\nimport polyglue.support.NativeObject\n\n/** The cart of a customer. */\ninterface Cart {\n    /** Adds an item and returns the new count. */\n    fun add(item: Item): Int\n    fun find(name: String): Item?\n"
        "    suspend fun checkout(coupon: String?): String\n    fun watch(changed: Changed)\n\n    companion object {\n        external fun create(): Cart\n    }\n}\n\nprivate class CartProxy(address: Long) : NativeObject(address), Cart {\n"
    )
    assert not any("/internal/" in path for path in files if path.startswith("kotlin/"))


def test_a_java_file_holds_a_type_and_a_proxy_of_its_package(tmp_path):
    files = generate(tmp_path, SHOP, "java")

    assert files["java/shop/Item.java"] == "package shop;\n\nimport java.util.List;\n\n/** One product of the cart. */\npublic record Item(long id, String name, Size size, Double price, List<String> tags) {}\n"
    assert files["java/shop/Changed.java"].startswith("package shop;\n\nimport polyglue.support.NativeObject;\n\n/** Called when the cart changes. */\n@FunctionalInterface\npublic interface Changed {\n    void invoke(Item item);\n}\n\nfinal class ChangedProxy extends NativeObject implements Changed {\n")
    assert "    CompletableFuture<String> checkout(String coupon);\n" in files["java/shop/Cart.java"]
    assert "    static Cart create() {\n        return CartProxy.create();\n    }\n" in files["java/shop/Cart.java"]
    assert "\nfinal class CartProxy extends NativeObject implements Cart {\n" in files["java/shop/Cart.java"]
    assert "    static native Cart create();\n" in files["java/shop/Cart.java"]
    assert not any("/internal/" in path for path in files if path.startswith("java/"))


# Each native function is one call, and JNI learns the classes from their names alone.
def test_jni_names_the_classes_and_calls_one_template(tmp_path):
    files = generate(tmp_path, SHOP, "kotlin")

    assert 'Class<shop::Item, polyglue::jni::Kotlin> : Names<"shop/Item", "id", "name", "size", "price", "tags"> {};' in files["bridge/jni/kotlin/shop/module-types.hpp"]
    assert 'Class<shop::Size, polyglue::jni::Kotlin> : Names<"shop/Size", "SMALL", "LARGE"> {};' in files["bridge/jni/kotlin/shop/module-types.hpp"]
    cart = files["bridge/jni/kotlin/shop/Cart.cpp"]
    assert "Java_shop_CartProxy_add(JNIEnv* env, jobject self, jobject item) { return Function<CartMethods::Add>::call(env, self, item); }" in cart
    assert "Java_shop_CartProxy_checkout(JNIEnv* env, jobject self, jobject coupon, jobject continuation) { return Function<CartMethods::Checkout>::start(env, self, coupon, continuation); }" in cart
    # C++ has one type for two callbacks with one signature, so the call names the callback.
    assert "Function<CartMethods::Watch, void(shop::kotlin::Changed)>::call" in cart


# JNI finds a class by a text that no compiler checks, so each one must be a class of the module in its package.
@pytest.mark.parametrize("language", ["java", "kotlin"])
def test_jni_names_only_classes_that_the_module_declares(tmp_path, language):
    source = SHOP + f'variant Payment {{ Cash; Card: string; }}\nflags Rights {{ Read = 1 }}\n@{language}.implementation("shop.AppStore")\ninterface Store {{ load(): int32; }}\n'
    files = generate(tmp_path, source, language, settings="parcelable: true")
    named = {name for path, text in files.items() if path.startswith("bridge/jni/") for name in re.findall(r'"(shop/[\w/]+)', text)}
    declared = {f"{path.removeprefix(f'{language}/').rpartition('/')[0]}/{name}" for path, text in files.items() if path.startswith(f"{language}/") for name in re.findall(r"\b(?:class|interface|object|record|enum) (?!class )(\w+)", text)}

    assert {"shop/Item", "shop/CartProxy", "shop/ChangedProxy", "shop/StoreImplementation"} <= named <= declared


# Java owns the models of a module with both languages, and each language keeps its own interfaces.
def test_java_and_kotlin_share_the_models_of_java(tmp_path):
    files = generate(tmp_path, SHOP, "java", "kotlin")

    assert "kotlin/shop/kotlin/Item.kt" not in files
    assert "import shop.Item\n" in files["kotlin/shop/kotlin/Cart.kt"]
    assert "Class<shop::Item, polyglue::jni::Kotlin> : Shared<shop::Item, Java> {};" in files["bridge/jni/kotlin/shop/module-types.hpp"]


# JNI finds the constructor of a record and the values of its fields whatever they hold, and an array compares by content.
def test_records_with_arrays_compare_by_content(tmp_path):
    source = "record Photo { name: string; data: bytes; other: optional<list<bytes>>; }\nvariant Shape { Circle: float64; Raw: array<int32>; Empty; }\n"
    files = generate(tmp_path, source, "kotlin")

    assert "    override fun equals(that: Any?): Boolean = that is Photo && ValueEquality.same(name, that.name) && ValueEquality.same(data, that.data) && ValueEquality.same(other, that.other)\n" in files["kotlin/shop/Photo.kt"]
    assert "    data class Circle(val value: Double) : Shape\n" in files["kotlin/shop/Shape.kt"]
    assert "    data object Empty : Shape\n" in files["kotlin/shop/Shape.kt"]
    assert "        override fun hashCode(): Int = ValueEquality.hash(value)\n" in files["kotlin/shop/Shape.kt"]
    # C++ has one type for a list and an array, so the description names the array.
    assert "using Types = std::tuple<std::type_identity<double>, std::type_identity<polyglue::jni::Array<std::int32_t>>, std::type_identity<void>>;" in files["bridge/jni/kotlin/shop/module-types.hpp"]


# Kotlin gives a method with an unsigned number another name in the JVM. These names are the ones its compiler wrote.
def test_native_names_follow_the_compiler_and_escape_what_jni_escapes(tmp_path):
    source = """
interface Meter {
    one(x: uint32): void;
    two(x: uint32, y: int32): string;
    ret(): uint32;
    nul(x: optional<uint32>): int32;
    arr(x: array<uint32>): array<uint64>;
    async sus(x: uint32): string;
    set_all(first: int32): void;
}
interface Pick +cpp { choose(value: int32): void; choose(value: string): void; choose(value: list<int32>): void; }
"""
    files = generate(tmp_path, source, "kotlin")
    meter, pick = files["bridge/jni/kotlin/shop/Meter.cpp"], files["bridge/jni/kotlin/shop/Pick.cpp"]

    for name in ("one-WZ4Q5Ns", "two-qim9Vi0", "ret-pVg5ArA", "nul-ExVfyTY", "arr-ehPNNiw", "sus-qim9Vi0"):
        assert f'>("{name}"' in meter
        assert f"MeterProxy_{name.replace('-', '_0002d')}(" in meter

    assert "PickProxy_choose__I(" in pick
    assert "PickProxy_choose__Ljava_lang_String_2(" in pick
    assert "PickProxy_choose__Ljava_util_List_2(" in pick


@pytest.mark.parametrize("language", ["java", "kotlin"])
def test_names_the_jvm_cannot_tell_apart_are_refused(tmp_path, language):
    code = f"{language.upper()}_NAME_COLLISION"

    assert refused(tmp_path, "interface Box { add(items: list<int32>): void; add(items: list<string>): void; }\n", language) == code
    assert refused(tmp_path, "interface Box { hashCode(): int32; }\n", language) == code
    assert refused(tmp_path, "record Creator { name: string; }\n", language, "parcelable: true") == code
    assert refused(tmp_path, "record Bag { data: DataRef; }\n", language, "parcelable: true") == "PARCELABLE_FIELD"
    assert refused(tmp_path, f"record Wide {{ {' '.join(f'n{index}: int64;' for index in range(121))} }}\n", language) == "JVM_PARAMETER_LIMIT"
    assert refused(tmp_path, f"interface Base +cpp {{ go(): void; }}\ninterface Child : Base +{language} {{ stop(): void; }}\n", language) == "NATIVE_UNSUPPORTED"


def test_each_language_refuses_what_only_it_cannot_write(tmp_path):
    assert refused(tmp_path, "record Box { native: string; }\n", "java") == "JAVA_NAME_COLLISION"
    assert refused(tmp_path, "record Box { notify: string; }\n", "java") == "JAVA_NAME_COLLISION"
    assert refused(tmp_path, "record Box { describeContents: string; }\n", "java", "parcelable: true") == "JAVA_NAME_COLLISION"
    assert refused(tmp_path, "const max: int32 = 1;\nrecord ShopConstants { name: string; }\n", "java") == "JAVA_NAME_COLLISION"
    # The classes that connect an interface to native code are in the package of the types.
    assert refused(tmp_path, "interface Cart +cpp { pay(): void; }\nrecord CartProxy { id: int32; }\n", "java") == "JAVA_NAME_COLLISION"
    assert refused(tmp_path, "callback Paid(): void;\nrecord PaidProxy { id: int32; }\n", "kotlin") == "KOTLIN_NAME_COLLISION"
    assert refused(tmp_path, '@kotlin.implementation("AppCart")\ninterface Cart { pay(): void; }\nrecord CartImplementation { id: int32; }\n', "kotlin") == "KOTLIN_NAME_COLLISION"
    assert refused(tmp_path, f"callback Many({', '.join(f'a{index}: int32' for index in range(23))}): void;\n", "kotlin") == "JVM_PARAMETER_LIMIT"
    # Kotlin quotes a word that it reads as code.
    assert "    val `object`: String,\n" in generate(tmp_path, "record Box { object: string; }\n", "kotlin")["kotlin/shop/Box.kt"]


# A type of the module can have the name of a type every file knows, and then the other one keeps its package.
def test_a_name_of_the_module_never_hides_another_type(tmp_path):
    source = "record List { items: list<string>; }\nrecord Instant { at: timestamp; }\n"
    assert "    val items: kotlin.collections.List<String>,\n" in generate(tmp_path, source, "kotlin")["kotlin/shop/List.kt"]
    files = generate(tmp_path, source, "java")
    assert "public record List(java.util.List<String> items) {}" in files["java/shop/List.java"]
    assert "public record Instant(java.time.Instant at) {}" in files["java/shop/Instant.java"]


VALUES = """
enum Level { Low = 1, High = 2 }
flags Access { Read = 1, Audit = 2147483648 }
const limit: int32 = 5;
const ratio: float32 = 0.1;
const greeting: string = "a $b \\"c\\"";
const smallest: int64 = -9223372036854775808;
const seal: bytes = [1, 255];
const steps: list<int16> = [1, 2];
record Options {
    name: string;
    level: Level = Level.High;
    tiny: int8 = 3;
    huge: uint64 = 18446744073709551615;
    wide: uint32 = 7;
    on: bool = true;
    pause: duration = "PT1S";
    at: timestamp = "2026-01-02T03:04:05Z";
    noon: time = "12:00";
    opened: date = "2026-01-02";
    marks: array<uint8> = [1, 2];
}
"""


def test_defaults_and_constants_are_literals_of_the_language(tmp_path):
    kotlin = generate(tmp_path, VALUES, "kotlin")
    options, constants = kotlin["kotlin/shop/Options.kt"], kotlin["kotlin/shop/Constants.kt"]

    for line in (
        "val level: Level = Level.HIGH,",
        "val tiny: Byte = 3,",
        "val huge: ULong = 18446744073709551615uL,",
        "val wide: UInt = 7u,",
        "val on: Boolean = true,",
        "val pause: Duration = Duration.ofNanos(1000000000L),",
        "val opened: LocalDate = LocalDate.of(2026, 1, 2),",
        "val marks: UByteArray = ubyteArrayOf(1u, 2u),",
    ):
        assert f"    {line}\n" in options

    assert "const val LIMIT: Int = 5\n" in constants
    assert "const val RATIO: Float = 0.1f\n" in constants
    assert 'const val GREETING: String = "a \\$b \\"c\\""\n' in constants
    assert "const val SMALLEST: Long = Long.MIN_VALUE\n" in constants
    assert "val SEAL: ByteArray get() = byteArrayOf(1, -1)\n" in constants
    assert "    infix fun or(other: Access): Access = Access(rawValue or other.rawValue)\n" in kotlin["kotlin/shop/Access.kt"]

    java = generate(tmp_path, VALUES, "java")
    options, constants = java["java/shop/Options.java"], java["java/shop/ShopConstants.java"]
    assert '    public Options(String name) {\n        this(name, Level.HIGH, (byte) 3, new BigInteger("18446744073709551615"), 7L, true, Duration.ofNanos(1000000000L), ' in options
    assert "new short[] {(short) 1, (short) 2});" in options
    assert "    public static final List<Short> STEPS = List.of(Short.valueOf((short) 1), Short.valueOf((short) 2));\n" in constants
    assert "    public static byte[] seal() {\n        return new byte[] {1, -1};\n    }\n" in constants
    assert "    public static final Access AUDIT = new Access(-2147483648);\n" in java["java/shop/Access.java"]


# A generic record is a generic class of the language, and each instance tells JNI the types its class forgets.
def test_generic_records_are_generic_classes(tmp_path):
    source = "record User { name: string; }\nrecord Page<T> { items: list<T>; next: optional<T>; }\nspecialize Page<User> as UserPage;\ninterface Book +cpp { open(page: Page<User>): Page<int32>; }\n"
    kotlin = generate(tmp_path, source, "kotlin")
    assert "data class Page<T>(\n    val items: List<T>,\n    val next: T? = null,\n)\n" in kotlin["kotlin/shop/Page.kt"]
    assert "typealias UserPage = Page<User>\n" in kotlin["kotlin/shop/UserPage.kt"]
    assert "using Types = std::tuple<std::vector<shop::User>, polyglue::jni::Erased<std::optional<shop::User>>>;" in kotlin["bridge/jni/kotlin/shop/module-types.hpp"]
    java = generate(tmp_path, source, "java")
    assert "public record Page<T>(List<T> items, T next) {}\n" in java["java/shop/Page.java"]
    assert "    Page<Integer> open(Page<User> page);\n" in java["java/shop/Book.java"]


# The class the IDL names is created by code of the module, so a class that is missing fails the build of the app.
def test_an_implementation_of_the_idl_is_created_by_the_module(tmp_path):
    source = '@{}.implementation("{}")\ninterface Clock {{ now(): int64; }}\n'
    kotlin = generate(tmp_path, source.format("kotlin", "KotlinClock"), "kotlin")
    assert "    @JvmStatic\n    fun create(): Clock = KotlinClock()\n" in kotlin["kotlin/shop/Clock.kt"]
    assert "\nprivate object ClockImplementation {\n" in kotlin["kotlin/shop/Clock.kt"]
    assert 'kotlinClock(polyglue::abi::serviceLanguageKotlin, "KotlinClock");' in kotlin["bridge/jni/kotlin/shop/Clock.cpp"]
    assert 'HostCalls::call<ClockMethods::Now>("now")' in kotlin["bridge/jni/kotlin/shop/Clock.cpp"]
    assert "        return new JavaClock();\n" in generate(tmp_path, source.format("java", "app.time.JavaClock"), "java")["java/shop/Clock.java"]


FEATURES = """
callback Fetch(id: uuid): optional<string>;
async callback Load(url: string, retry: optional<Fetch>): bytes;
/// Something that lives.
interface Animal { name(): string; }
interface Dog : Animal { bark(times: uint8): void; greet(other: WeakRef<Animal>): Result<Dog, string>; }
record Pack { dogs: list<Dog>; fetch: Fetch; ages: map<string, uint16>; ids: set<uuid>; raw: list<uint8>; }
interface Kennel +cpp {
    static open(load: Load): Kennel;
    static async warm(pack: Pack): void;
    walk(speed: float32): Stream<Animal>;
    scan(view: DataView, data: DataRef, seen: timestamp): array<bool>;
    nothing(): Result<void, string>;
}
interface Limits { const Top: int32 = 9; const Name: string = "limits"; }
"""


def test_kotlin_writes_every_feature_with_its_own_types(tmp_path):
    files = generate(tmp_path, FEATURES, "kotlin")

    assert "typealias Load = suspend (url: String, retry: Fetch?) -> ByteArray\n" in files["kotlin/shop/Load.kt"]
    assert "interface Dog : Animal {\n    fun bark(times: UByte)\n    fun greet(other: PolyGlueWeakRef<Animal>): PolyGlueResult<Dog, String>\n}\n" in files["kotlin/shop/Dog.kt"]
    assert "    val ages: Map<String, UShort>,\n    val ids: Set<UUID>,\n    val raw: List<UByte>,\n" in files["kotlin/shop/Pack.kt"]
    kennel = files["kotlin/shop/Kennel.kt"]
    assert "    fun walk(speed: Float): Flow<Animal>\n    fun scan(view: PolyGlueData, data: PolyGlueData, seen: Instant): BooleanArray\n    fun nothing(): PolyGlueResult<Unit, String>\n" in kennel
    assert "        external suspend fun warm(pack: Pack)\n" in kennel
    assert 'object Limits {\n    const val TOP: Int = 9\n    const val NAME: String = "limits"\n}\n' in files["kotlin/shop/Limits.kt"]
    assert "private class LoadProxy(address: Long) : NativeObject(address), suspend (String, Fetch?) -> ByteArray {\n    external override suspend fun invoke(url: String, retry: Fetch?): ByteArray\n}\n" in files["kotlin/shop/Load.kt"]

    # A group of constants calls nothing, and a list of small numbers is no block of bytes.
    assert "bridge/jni/kotlin/shop/Limits.cpp" not in files
    assert "using Types = std::tuple<std::vector<std::shared_ptr<shop::Dog>>, shop::kotlin::Fetch, std::map<std::string, std::uint16_t>, std::set<polyglue::Uuid>, polyglue::jni::List<std::uint8_t>>;" in files["bridge/jni/kotlin/shop/module-types.hpp"]
    assert "namespace shop::kotlin {\n\nstruct Fetch;\n\n}" in files["bridge/jni/kotlin/shop/module-types.hpp"]
    assert "using Signature = std::vector<std::uint8_t>(std::string, std::optional<shop::kotlin::Fetch>);" in files["bridge/jni/kotlin/shop/module-types.hpp"]
    # A Dog also has the methods of its base, which C++ calls through the class of the Dog.
    assert 'std::string name() override { return HostCalls::call<DogMethods::Name>("name"); }' in files["bridge/jni/kotlin/shop/Dog.cpp"]


def test_java_writes_every_feature_with_its_own_types(tmp_path):
    files = generate(tmp_path, FEATURES, "java")

    assert "@FunctionalInterface\npublic interface Load {\n    CompletableFuture<byte[]> invoke(String url, Fetch retry);\n}\n" in files["java/shop/Load.java"]
    assert "public interface Dog extends Animal {\n    void bark(short times);\n\n    PolyGlueResult<Dog, String> greet(PolyGlueWeakRef<Animal> other);\n}\n" in files["java/shop/Dog.java"]
    assert "Map<String, Integer> ages, Set<UUID> ids, List<Short> raw)" in files["java/shop/Pack.java"]
    assert "    Flow.Publisher<Animal> walk(float speed);\n" in files["java/shop/Kennel.java"]
    assert "    boolean[] scan(PolyGlueData view, PolyGlueData data, Instant seen);\n\n    PolyGlueResult<Void, String> nothing();\n" in files["java/shop/Kennel.java"]
    assert '    public static final int TOP = 9;\n    public static final String NAME = "limits";\n\n    private Limits() {}\n' in files["java/shop/Limits.java"]


# A record with parcelable gives Android its bytes through one call of the support.
def test_parcelable_records_and_variants_cross_as_bytes(tmp_path):
    source = "record Trip { name: string; photo: bytes; count: int32 = 1; }\nvariant Stop { Place: string; End; }\nenum Mode { On = 1 }\n"
    kotlin = generate(tmp_path, source, "kotlin", settings="parcelable: true")
    assert ") : Parcelable {\n" in kotlin["kotlin/shop/Trip.kt"] and "sealed interface Stop : Parcelable {\n" in kotlin["kotlin/shop/Stop.kt"]
    assert "    override fun writeToParcel(dest: Parcel, flags: Int) = dest.writeByteArray(ParcelBytes.write(this))\n" in kotlin["kotlin/shop/Trip.kt"]
    assert "static const polyglue::jni::TypedParcel<shop::Stop, polyglue::jni::Kotlin> parcel;\n" in kotlin["bridge/jni/kotlin/shop/Stop.cpp"]
    java = generate(tmp_path, source, "java", settings="parcelable: true")
    assert "byte[] photo, int count) implements Parcelable {\n" in java["java/shop/Trip.java"]
    assert "    public static final Parcelable.Creator<Trip> CREATOR = new Parcelable.Creator<Trip>() {\n" in java["java/shop/Trip.java"]
    assert "    default int describeContents() {\n" in java["java/shop/Stop.java"]


# The deprecation of the IDL reaches the caller, and the generated code around it stays free of warnings.
def test_deprecated_declarations_say_what_to_use(tmp_path):
    source = '@deprecated("Use Person")\nrecord Member { /// The full name.\n name: string; }\n@deprecated("Use Shop")\ninterface Store +cpp { static create(): Store; open(): void; }\n'
    kotlin = generate(tmp_path, source, "kotlin")
    assert '@Deprecated("Use Person")\ndata class Member(\n    /** The full name. */\n    val name: String,\n)\n' in kotlin["kotlin/shop/Member.kt"]
    assert "#include <polyglue/deprecated-begin.hpp>\n" in kotlin["bridge/jni/kotlin/shop/Store.cpp"]
    assert "public record Member(\n    /** The full name. */\n    String name\n) {}\n" in generate(tmp_path, source, "java")["java/shop/Member.java"]


@pytest.mark.parametrize("language", ["java", "kotlin"])
def test_a_type_of_the_app_crosses_through_its_adapter(tmp_path, language):
    adapter = "to_representation: toSpot, from_representation: fromSpot"
    cpp = f"  cpp: {{type: app::Point, includes: [app/point.hpp], adapter: {{type: app::PointAdapter, includes: [app/point-adapter.hpp], {adapter}}}}}\n"
    host = f"  {language}: {{type: app.maps.Point, imports: [app.maps.Point, app.maps.PointAdapter], adapter: {{type: app.maps.PointAdapter, {adapter}}}}}\n"
    (tmp_path / "point.yaml").write_text(f"schema_version: 1\nname: Point\nversion: 1.0.0\nrepresentation: shop.Spot\nsemantics: value\nownership: value\ntargets:\n{cpp}{host}", encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: shop}}\nsources: [module.idl]\nexternal_types: [point.yaml]\ntargets: {{cpp: {{}}, {language}: {{}}}}\n", encoding="utf-8")
    (tmp_path / "module.idl").write_text("record Spot { x: float64; }\ninterface Map +cpp { move(point: Point, note: optional<Point>): list<Point>; move(point: string): void; }\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate(language, tmp_path / "out")
    suffix = {"java": "java", "kotlin": "kt"}[language]
    read = lambda path: (tmp_path / "out" / path).read_text(encoding="utf-8")

    assert f"import app.maps.Point{';' if language == 'java' else ''}\n" in read(f"{language}/shop/Map.{suffix}")
    assert "PointAdapter.toSpot(value)" in read(f"{language}/shop/internal/PointConversion.{suffix}")
    assert 'struct Point : polyglue::jni::Adapted<app::Point, shop::Spot, "shop/internal/PointConversion"> {};' in read(f"bridge/jni/{language}/shop/module-types.hpp")
    assert f"std::vector<shop::{language}::Point>(shop::{language}::Point, std::optional<shop::{language}::Point>)" in read(f"bridge/jni/{language}/shop/Map.cpp")
    assert "MapProxy_move__Lapp_maps_Point_2Lapp_maps_Point_2(" in read(f"bridge/jni/{language}/shop/Map.cpp")


# Without an adapter in C++, the C++ type is the representation and only the JVM converts it.
def test_an_adapter_of_the_jvm_alone_converts_the_representation(tmp_path):
    adapter = "adapter: {type: app.Adapter, to_representation: pack, from_representation: unpack}"
    descriptors = {"distance": "float64", "place": "shop.Spot"}

    for name, representation in descriptors.items():
        host = name.capitalize()
        (tmp_path / f"{name}.yaml").write_text(f"schema_version: 1\nname: {host}\nversion: 1.0.0\nrepresentation: {representation}\nsemantics: value\nownership: value\ntargets:\n  cpp: {{expose_representation: true}}\n  kotlin: {{type: app.{host}, imports: [app.{host}, app.Adapter], {adapter}}}\n", encoding="utf-8")

    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [module.idl]\nexternal_types: [distance.yaml, place.yaml]\ntargets: {cpp: {}, kotlin: {}}\n", encoding="utf-8")
    (tmp_path / "module.idl").write_text("record Spot { x: float64; }\nrecord Leg { length: Distance; end: Place; }\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("kotlin", tmp_path / "out")
    distance = (tmp_path / "out/bridge/jni/kotlin/shop/module-types.hpp").read_text(encoding="utf-8")
    place = (tmp_path / "out/bridge/jni/kotlin/shop/module-types.hpp").read_text(encoding="utf-8")

    assert 'polyglue::jni::Adapted<double, double, "shop/internal/DistanceConversion">' in distance
    assert "#include <shop/Spot.hpp>\n" in place and 'polyglue::jni::Adapted<shop::Spot, shop::Spot, "shop/internal/PlaceConversion">' in place
    assert "std::tuple<shop::kotlin::Distance, shop::kotlin::Place>" in (tmp_path / "out/bridge/jni/kotlin/shop/module-types.hpp").read_text(encoding="utf-8")


@pytest.mark.parametrize(("declared", "literal", "kotlin"), [("float32", "null", "Float? = null"), ("float32", "0.0", "Float? = 0.0f"), ("array<float32>", "null", "FloatArray? = null")])
def test_optional_defaults_keep_their_value(tmp_path, declared, literal, kotlin):
    files = generate(tmp_path, f"record Box {{ size: optional<{declared}> = {literal}; }}\n", "kotlin")
    assert f"    val size: {kotlin},\n" in files["kotlin/shop/Box.kt"]


def test_an_absent_default_of_java_is_null(tmp_path):
    files = generate(tmp_path, "record Box { id: int32; size: optional<array<float32>> = null; }\n", "java")
    assert "this(id, null);" in files["java/shop/Box.java"]


# The Kotlin compiler returns the box of a signed number from the class of a function, and an unsigned number as it is.
def test_the_class_of_a_kotlin_function_returns_what_its_compiler_writes(tmp_path):
    files = generate(tmp_path, "callback Lap(lap: int32): bool;\ncallback Count(from: uint32): uint32;\ncallback Stop(): void;\n", "kotlin")
    assert "JNIEXPORT jobject JNICALL Java_shop_LapProxy_invoke(JNIEnv* env, jobject self, jint lap) { return polyglue::jni::CallbackFunction<Lap>::call(env, self, lap); }" in files["bridge/jni/kotlin/shop/Lap.cpp"]
    assert "JNIEXPORT jint JNICALL Java_shop_CountProxy_invoke_0002dIKrLr70(" in files["bridge/jni/kotlin/shop/Count.cpp"]
    assert "JNIEXPORT void JNICALL Java_shop_StopProxy_invoke(" in files["bridge/jni/kotlin/shop/Stop.cpp"]
    assert "JNIEXPORT jboolean JNICALL" in generate(tmp_path, "callback Lap(lap: int32): bool;\n", "java")["bridge/jni/java/shop/Lap.cpp"]


def test_kotlin_regeneration_retires_files_it_no_longer_emits_without_losing_edits(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    source = tmp_path / "demo.idl"
    source.write_text("record First { id: uint64; } record Kept { id: uint64; }", encoding="utf-8")
    root = tmp_path / "output"
    Compiler.from_file(config).generate("kotlin", root)
    kotlin = root / "kotlin/demo"
    edited = kotlin / "First.kt"
    edited.write_text("edited", encoding="utf-8")
    source.write_text("record Second { id: uint64; }", encoding="utf-8")

    manifest = (root / "polyglue-manifest.json").read_bytes()

    # Gradle compiles the whole folder, so nothing is written while an edited file that the IDL retired is still in it.
    with pytest.raises(SemanticError, match="no longer produces this file, and it was edited") as raised:
        Compiler.from_file(config).generate("kotlin", root)

    assert raised.value.code == "OUTPUT_RETIRED" and raised.value.span.source_name == edited.as_posix()
    assert edited.read_text(encoding="utf-8") == "edited"
    assert (kotlin / "Kept.kt").is_file() and not (kotlin / "Second.kt").exists()
    assert (root / "polyglue-manifest.json").read_bytes() == manifest

    edited.unlink()
    Compiler.from_file(config).generate("kotlin", root)

    assert {path.name for path in kotlin.glob("*.kt")} & {"First.kt", "Kept.kt", "Second.kt"} == {"Second.kt"}
    recorded = json.loads((root / "polyglue-manifest.json").read_text(encoding="utf-8"))["bundles"]["demo"]["kotlin"]["files"]
    assert "kotlin/demo/Second.kt" in recorded and not {"kotlin/demo/First.kt", "kotlin/demo/Kept.kt"} & recorded.keys()


# Only an array needs the comparison of the support, also inside one instance of a generic record. The language compares everything else.
@pytest.mark.parametrize(("argument", "compared"), [("string", False), ("float64", False), ("list<Name>", False), ("bytes", True), ("list<array<int32>>", True)])
def test_a_record_compares_content_only_when_it_holds_an_array(tmp_path, argument, compared):
    source = f"record Name {{ text: string; }} record Box<T> {{ value: T; }} record Plain {{ value: {argument}; }} variant Choice {{ One: {argument}; }} interface Shop {{ open(box: Box<{argument}>): void; }}"

    for language, suffix in (("kotlin", "kt"), ("java", "java")):
        files = generate(tmp_path, source, language)
        assert [("ValueEquality.same(" in files[f"{language}/shop/{name}.{suffix}"]) for name in ("Box", "Plain", "Choice", "Name")] == [compared, compared, compared, False]


# Blank lines and indentation come from many templates, so one source with every kind of declaration checks them together.
@pytest.mark.parametrize("language", ["java", "kotlin"])
def test_generated_sources_have_one_blank_line_and_four_spaces(tmp_path, language):
    source = """/// The size.
enum Size { small = 1, large = 2 }
flags Access { read = 1, write = 2 }
const LIMIT: int32 = 3;
record Item { id: int64; size: Size; photo: bytes; note: optional<string> = "none"; }
record Page<T> { items: list<T>; }
variant Payment { cash; card: string; slip: bytes; }
callback Changed(item: Item): bool;
interface Cart +cpp {
    const LIMIT: int32 = 2;
    /// Creates a cart.
    static create(): Cart;
    add(item: Item): void;
    async pay(by: Payment): Item;
    watch(changed: Changed): void;
    changes(): Stream<Item>;
    page(): Page<Item>;
}
"""
    files = {path: text for path, text in generate(tmp_path, source, language).items() if path.startswith(f"{language}/")}
    assert len(files) == 8

    for path, text in files.items():
        lines = text.splitlines()
        code = [line for line in lines if not line.lstrip().startswith("*")]
        assert "\n\n\n" not in text and "{\n\n" not in text and all(line == line.rstrip() for line in lines), path
        depth = 0

        for line in (line for line in code if line and not line.lstrip().startswith(("/", "@"))):
            level = depth - line.lstrip().startswith(("}", ")"))
            assert len(line) - len(line.lstrip()) == 4 * level, (path, line)
            depth += sum(line.count(mark) for mark in "{(") - sum(line.count(mark) for mark in "})")
