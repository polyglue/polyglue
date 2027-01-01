from pathlib import Path

import pytest
from swift_output import swift_text

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

KIND = 'interface FeaturedKind +cpp { /// A wide picture.\n const Banner: string = "banner"; const SmallModel1: string = "small_model_1"; @deprecated("Use Banner.") const Quoted: string = "a \\"b\\" $c \\\\ é\\n"; } '
LEVEL = "interface Level { const Unknown: int32 = -1; const Lowest: int64 = -9223372036854775808; const Ratio: float64 = 0.1; const Step: float32 = 0.3; const Strict: bool = true; const Tiny: int8 = -5; const Port: uint16 = 8080; } "
CLOCK = 'interface Clock { const Zone: string = "UTC"; now(): int64; } interface Store +cpp { const MaxItems: int32 = 20; static open(): Store; count(): int32; } interface Tools +cpp { const Version: int32 = 4; static reset(): void; }'


def generate(tmp_path: Path, target: str, source: str = KIND + LEVEL + CLOCK, options: str = "{}") -> Path:
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  {target}: {options}\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / target)
    return tmp_path / target


def read(folder: Path, name: str) -> str:
    # The bridge has files with the same names as the public ones, so a test names their folder.
    hidden = {"support"} if "/" in name else {"support", "bridge", "internal"}
    found = [path for path in folder.rglob(name) if not hidden & set(path.relative_to(folder).parts)]
    assert len(found) == 1, (name, found)
    return found[0].read_text(encoding="utf-8")


def failure(tmp_path: Path, source: str, target: str = "cpp") -> SemanticError:
    with pytest.raises(SemanticError) as raised:
        generate(tmp_path, target, source)

    return raised.value


def test_c_and_cpp_group_constants_under_the_interface(tmp_path):
    output = generate(tmp_path, "c")
    kind = read(output, "FeaturedKind.hpp")

    assert "#define DEMO_LEVEL_UNKNOWN (-1)\n" in read(output, "level.h") and "#define DEMO_LEVEL_STRICT 1\n" in read(output, "level.h")
    assert '/// A wide picture.\nstatic const polyglue_bytes_view DEMO_FEATURED_KIND_BANNER = {(const uint8_t *)"banner", 6};' in read(output, "featured-kind.h")
    assert 'static constexpr std::string_view BANNER = "banner";' in kind and "FeaturedKind() = delete;" in kind
    assert "#include <string_view>\n" in kind and "#include <string>\n" not in kind
    assert "[[deprecated(" in kind[kind.index("SMALL_MODEL_1") : kind.index("QUOTED")]
    assert "static constexpr std::int32_t MAX_ITEMS = 20;" in read(output, "Store.hpp")

    # A group calls nothing, so nothing describes it to the support.
    assert not (output / "bridge/common/demo/FeaturedKind.hpp").exists() and not (output / "c/internal/demo/featured-kind.cpp").exists()


# Kotlin and Java read the values at compile time, so an annotation or a when branch can name them.
def test_jvm_constants_are_compile_time_values_with_readable_text(tmp_path):
    kotlin = generate(tmp_path, "kotlin")
    java = generate(tmp_path, "java")
    level = read(kotlin, "Level.kt")

    assert "object FeaturedKind {" in read(kotlin, "FeaturedKind.kt")
    assert 'const val BANNER: String = "banner"' in read(kotlin, "FeaturedKind.kt")
    assert r'const val QUOTED: String = "a \"b\" \$c \\ \u00e9\n"' in read(kotlin, "FeaturedKind.kt")
    assert "UNKNOWN: Int = -1\n" in level and "LOWEST: Long = Long.MIN_VALUE\n" in level and "RATIO: Double = 0.1\n" in level
    assert "STEP: Float = 0.3f\n" in level and "STRICT: Boolean = true\n" in level and "TINY: Byte = -5\n" in level and "PORT: UShort = 8080u\n" in level
    assert "    companion object {\n        const val MAX_ITEMS: Int = 20\n" in read(kotlin, "Store.kt")
    assert r'String QUOTED = "a \"b\" $c \\ \u00e9\n";' in read(java, "FeaturedKind.java")
    assert "    int MAX_ITEMS = 20;" in read(java, "Store.java") and '    String ZONE = "UTC";' in read(java, "Clock.java")


def test_apple_constants_are_static_members_and_globals(tmp_path):
    swift = swift_text(generate(tmp_path, "swift"))
    objc = generate(tmp_path, "objc")

    assert 'public enum FeaturedKind {\n    /// A wide picture.\n    public static let banner: String = "banner"\n' in swift
    assert "public enum ClockStatics {\n    public static let zone:" in swift and "    public static let maxItems: Int32 = 20\n" in swift
    assert "public static let version: Int32 = 4\n" in swift[swift.index("public enum Tools {") :]
    assert "FOUNDATION_EXPORT NSString *const DemoFeaturedKindBanner NS_SWIFT_NAME(FeaturedKind.banner);" in read(objc, "demo-featured-kind.h")
    assert "NSString *const DemoFeaturedKindBanner = " in read(objc, "internal/demo-featured-kind.mm")
    assert "static const int32_t DemoLevelUnknown NS_SWIFT_NAME(Level.unknown) = (-1);" in read(objc, "demo-level.h")
    assert "NS_SWIFT_NAME(ClockZone);" in read(objc, "demo-clock.h")


def test_dart_javascript_python_and_csharp_constants_are_static_members(tmp_path):
    dart = generate(tmp_path, "dart")
    wasm = generate(tmp_path, "wasm")
    python = generate(tmp_path, "python")
    csharp = generate(tmp_path, "csharp")

    assert 'static const String banner = "banner";' in read(dart, "featured_kind.dart") and 'static const String zone = "UTC";' in read(dart, "clock.dart")
    assert '    static BANNER = "banner";\n' in read(wasm, "demo.mjs") and "static readonly BANNER: string;" in read(wasm, "demo.d.mts")
    assert "static readonly MAX_ITEMS: number;" in read(wasm, "demo.d.mts")
    assert '    # A wide picture.\n    BANNER: Final[str] = "banner"\n' in read(python, "featured_kind.py") and "    # Deprecated: Use Banner.\n" in read(python, "featured_kind.py")
    assert "    MAX_ITEMS: Final[int] = 20\n\n    @" in read(python, "store.py")
    assert 'public const string Banner = "banner";' in read(csharp, "FeaturedKind.cs") and "const int MaxItems = 20;" in read(csharp, "Store.cs")


# A group has nothing to call, so it gets no proxy, provider, binding or service slot.
@pytest.mark.parametrize(("target", "binding"), [("kotlin", "FeaturedKindBinding.kt"), ("java", "FeaturedKindBinding.java"), ("csharp", "FeaturedKindProxy.cs")])
def test_a_group_of_constants_has_no_binding(tmp_path, target, binding):
    output = generate(tmp_path, target, KIND)

    assert not list(output.rglob(binding))


# A default names a constant of its own module or of another one, and two groups may share a member name.
def test_a_field_default_reads_a_constant_of_an_interface(tmp_path):
    shared = tmp_path / "shared"
    shared.mkdir()
    (shared / "shared.idl").write_text('interface PageKind { const Home: string = "home"; const Error: string = PageKind.Home; }', encoding="utf-8")
    (shared / "module.yaml").write_text("module: {name: shared}\nsources: [shared.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text("import shared.PageKind; interface Status { const Error: int32 = 7; } record Page { kind: string = PageKind.Error; status: optional<int32> = Status.Error; }", encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\ndependencies: {shared: {path: shared/module.yaml}}\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("kotlin", tmp_path / "kotlin")
    page = read(tmp_path / "kotlin", "Page.kt")

    assert 'val kind: String = "home"' in page and "val status: Int? = 7" in page


@pytest.mark.parametrize(
    ("source", "code"),
    [
        ("interface Level { const Low: int32 = 1; const Low: int32 = 2; }", "DUPLICATE_MEMBER"),
        ("interface Level +cpp { const low: int32 = 1; static low(): int32; }", "DUPLICATE_MEMBER"),
        ("interface Level { const Low: int32 = 1; const low: int32 = 2; }", "NATIVE_NAME_COLLISION"),
        ("interface Level { const Days: list<int32> = [1]; }", "NATIVE_UNSUPPORTED"),
        ("interface Level { const Day: optional<int32> = 1; }", "NATIVE_UNSUPPORTED"),
        ("enum Mode { On = 1 } interface Level { const Start: Mode = Mode.On; }", "NATIVE_UNSUPPORTED"),
        ('interface Level { const Low: int32 = "low"; }', "INVALID_LITERAL_TYPE"),
        ("interface Level { const Low: int32 = 3000000000; }", "INTEGER_RANGE"),
        ("interface Level { const Low: int32 = Level.High; }", "UNKNOWN_CONSTANT"),
        ("interface Level { const Low: int32 = Level.High; const High: int32 = Level.Low; }", "CONSTANT_CYCLE"),
        ("interface Level { const Low: int32 = 1; } record Page { name: string = Level.Low; }", "REFERENCE_TYPE_MISMATCH"),
        ("interface Level { const Low: int32 = 1; } interface Meter { read(level: Level): void; }", "INVALID_STATIC_VALUE"),
        ("interface Level { const Low: int32 = 1; } interface Meter : Level { read(): void; }", "INVALID_STATIC_BASE"),
        ("interface Level { @swift.nothrow const Low: int32 = 1; }", "ANNOTATION_PLACEMENT"),
        ('@kotlin.implementation("app.Level") interface Level { const Low: int32 = 1; }', "ANNOTATION_PLACEMENT"),
        ("interface Level {}", "EMPTY_INTERFACE"),
    ],
)
def test_rejects_constants_an_interface_cannot_hold(tmp_path, source, code):
    assert failure(tmp_path, source).code == code


# The value of a constant never changes the contract of the calls beside it, so a new value keeps the interface compatible.
def test_a_constant_keeps_the_contract_of_its_interface(tmp_path):
    contracts = []

    for value in ("const Zone: int32 = 1; ", "const Zone: int32 = 2; ", ""):
        (tmp_path / "demo.idl").write_text(f"interface Clock {{ {value}now(): int64; }}", encoding="utf-8")
        (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
        contracts.append(Compiler.from_file(tmp_path / "module.yaml").lowered("cpp", ("demo",)).interfaces[0].contract)

    assert len(set(contracts)) == 1


# Every target writes another name than the plain word, so a word one language reserves is a fine name.
@pytest.mark.parametrize("target", ["c", "cpp", "swift", "objc", "kotlin", "java", "wasm", "python", "csharp"])
def test_a_constant_may_be_named_after_a_keyword(tmp_path, target):
    generate(tmp_path, target, 'const Public: int32 = 1; interface Theme { const Default: string = "d"; const New: string = "n"; const Class: string = "c"; const Nil: string = "x"; }')


@pytest.mark.parametrize(
    ("target", "source", "code"),
    [
        ("cpp", 'interface Q { const Null: string = "x"; }', "NATIVE_NAME"),
        ("dart", "interface Animal { low(): int32; } interface Dog : Animal { const Low: int32 = 1; bark(): int32; }", "DART_NAME_COLLISION"),
        ("dart", 'interface Theme { const Default: string = "d"; }', "DART_NAME_COLLISION"),
        ("swift", "interface Store +cpp { const Limit: int32 = 20; count(): int32; } interface Shelf : Store +cpp { const Limit: int32 = 21; size(): int32; }", "SWIFT_NAME_COLLISION"),
        ("csharp", 'interface Store +cpp { const Dispose: string = "x"; count(): int32; }', "CSHARP_NAME_COLLISION"),
    ],
)
def test_a_name_a_language_cannot_declare_fails_with_the_way_to_rename_it(tmp_path, target, source, code):
    error = failure(tmp_path, source, target)

    assert error.code == code and "Rename it with @" in str(error)


def test_a_naming_policy_that_reaches_a_reserved_word(tmp_path):
    source = 'interface Theme { const Val: string = "v"; @cpp.name("NONE") const Null: string = "n"; const In: string = "i"; const Prototype: string = "p"; }'
    policy = "{naming: {constants: {case: snake_case}}}"

    assert 'const val `val`: String = "v"' in read(generate(tmp_path, "kotlin", source, policy), "Theme.kt")

    for target, code in (("java", "JAVA_NAME_COLLISION"), ("python", "PYTHON_NAME_COLLISION"), ("wasm", "WASM_NAME_COLLISION")):
        with pytest.raises(SemanticError) as raised:
            generate(tmp_path, target, source, policy)

        assert raised.value.code == code


def test_objc_and_dart_follow_custom_names_and_the_naming_policy(tmp_path):
    source = 'interface Kind { @objc.name("objcOne") @dart.name("dartOne") const ShowMore: string = "s"; const Plain: string = "p"; }'
    policy = "{naming: {constants: {prefix: k, case: PascalCase}}}"
    header = read(generate(tmp_path, "objc", source, policy), "demo-kind.h")

    assert "DemoKindObjcOne NS_SWIFT_NAME(Kind.objcOne);" in header and "DemoKindKPlain NS_SWIFT_NAME(Kind.plain);" in header
    assert "String dartOne = " in read(generate(tmp_path, "dart", source, policy), "kind.dart") and "String kPlain = " in read(tmp_path / "dart", "kind.dart")


def test_csharp_marks_a_constant_that_hides_one_of_its_base(tmp_path):
    output = generate(tmp_path, "csharp", "interface Store +cpp { const Limit: int32 = 20; count(): int32; } interface Shelf : Store +cpp { const Limit: int32 = 21; size(): int32; }")

    assert "new const int Limit = " in read(output, "Shelf.cs") and "    const int Limit = " in read(output, "Store.cs")


# Kotlin reads the digits straight as a float32, so digits checked through a double can be one bit off and the largest value has no shorter form.
def test_kotlin_writes_the_exact_float32_with_the_fewest_digits(tmp_path):
    source = "interface Level { const Top: float32 = 3.4028235e38; const Bottom: float32 = -3.4028235e38; const Tie: float32 = 7.0385313e-26; const Tiny: float32 = 1e-45; const Zero: float32 = -0.0; const Third: float32 = 0.3; }"
    level = read(generate(tmp_path, "kotlin", source), "Level.kt")

    assert "TOP: Float = 3.4028235e+38f\n" in level and "BOTTOM: Float = -3.4028235e+38f\n" in level
    assert "TIE: Float = 7.0385313e-26f\n" in level and "TINY: Float = 1e-45f\n" in level
    assert "ZERO: Float = -0.0f\n" in level and "THIRD: Float = 0.3f\n" in level


# An app may name a member explicitly in one language.
def test_a_constant_takes_the_name_of_its_target(tmp_path):
    output = generate(tmp_path, "kotlin", 'interface Level { @kotlin.name("LOWEST") const Low: int32 = 1; }')

    assert "const val LOWEST: Int = 1" in read(output, "Level.kt")


# Swift, Objective-C and Dart spell constants in camelCase like operations, so the two cannot share a name there.
def test_dart_rejects_a_constant_that_takes_the_name_of_an_operation(tmp_path):
    assert failure(tmp_path, "interface Level +cpp { const Low: int32 = 1; static low(): int32; }", "dart").code == "NATIVE_NAME_COLLISION"
