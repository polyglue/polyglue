import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
enum Size { Small = 1, Large = 2, }
flags Storage { Fresh = 1, Frozen = 2, }
record Item { name: string; size: Size; storage: Storage; }
interface Cart +cpp {
    static create(): Cart;
    add(item: Item): Item;
    sizes(size: Size, storage: Storage): list<Size>;
    kept(): list<Storage>;
    async checkout(): Item;
}
"""


def module(tmp_path, targets: str, source: str = SOURCE, name: str = "shop", dependencies: str = "") -> Compiler:
    tmp_path.mkdir(parents=True, exist_ok=True)
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: {name}}}\nsources: [{name}.idl]\n{dependencies}targets:\n  cpp: {{}}\n  {targets}\n", encoding="utf-8")
    (tmp_path / f"{name}.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


# When a module declares both JVM targets, Java declares the models and Kotlin declares only its own interfaces, which use the Java classes and the Java codecs.
def test_java_owns_the_models_and_kotlin_uses_them(tmp_path):
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {}")
    compiler.generate("java", tmp_path / "java")
    compiler.generate("kotlin", tmp_path / "kotlin")
    kotlin = tmp_path / "kotlin/kotlin/app/shop/kotlin"

    assert sorted(path.name for path in kotlin.glob("*.kt") if not path.name.startswith("polyglue-")) == ["Cart.kt", "CartBinding.kt", "CartRegistry.kt", "CartWeakRef.kt"]
    assert (tmp_path / "java/java/app/shop/Item.java").is_file()

    codecs = (tmp_path / "java/java/app/shop/PolyGlueCodecs.java").read_text(encoding="utf-8")
    assert "public final class PolyGlueCodecs {" in codecs
    assert "    public static Item readItem(long[] words, int offset, byte[][] references) {" in codecs

    cart = (kotlin / "Cart.kt").read_text(encoding="utf-8")
    assert "    fun `add`(`item`: `app`.`shop`.Item): `app`.`shop`.Item" in cart
    assert "    suspend fun `checkout`(): `app`.`shop`.Item" in cart

    binding = (kotlin / "CartBinding.kt").read_text(encoding="utf-8")
    assert "`app`.`shop`.PolyGlueCodecs.writeItem(`item`, polyglueInput, 0, polyglueInputBytes, 1)" in binding
    assert "return `app`.`shop`.PolyGlueCodecs.readItem(polyglueResult, 0, polyglueResultBytes)" in binding
    assert "polyglueInput[0] = `size`.rawValue().toUInt().toLong()" in binding
    assert "polyglueInput[1] = `storage`.rawValue().toUInt().toLong()" in binding

    arrays = (kotlin / "polyglue-arrays.kt").read_text(encoding="utf-8")
    assert "buffer.putInt(item.rawValue())" in arrays
    assert "`app`.`shop`.Size.fromRawValue(buffer.getInt())" in arrays
    assert "`app`.`shop`.Storage.fromBits(buffer.getInt())" in arrays

    # Each JVM glue keeps its classes in its own namespace, so both link into one app binary.
    assert "namespace shop::detail::java {" in (tmp_path / "java/shop-java.cpp").read_text(encoding="utf-8")
    assert "namespace shop::detail::kotlin {" in (tmp_path / "kotlin/shop-kotlin.cpp").read_text(encoding="utf-8")


# A Kotlin-only module and a module that gives the models to Kotlin keep Kotlin's own classes, and the Java codecs stay private to the Java package.
def test_kotlin_owns_its_models_when_the_yaml_chooses_it(tmp_path):
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {model_source: kotlin}")
    compiler.generate("java", tmp_path / "java")
    compiler.generate("kotlin", tmp_path / "kotlin")
    kotlin = tmp_path / "kotlin/kotlin/app/shop/kotlin"

    assert (kotlin / "Item.kt").is_file()
    assert "polyglueInput[0] = `size`.rawValue.toUInt().toLong()" in (kotlin / "CartBinding.kt").read_text(encoding="utf-8")
    assert "Storage.fromBits(buffer.getInt().toUInt())" in (kotlin / "polyglue-arrays.kt").read_text(encoding="utf-8")
    assert "\nfinal class PolyGlueCodecs {" in (tmp_path / "java/java/app/shop/PolyGlueCodecs.java").read_text(encoding="utf-8")


def test_java_models_need_a_java_target(tmp_path):
    with pytest.raises(SemanticError, match="targets.kotlin.model_source is java, but the module declares no java target") as error:
        module(tmp_path, "kotlin: {model_source: java}").generate("kotlin", tmp_path / "kotlin")

    assert error.value.code == "CONFIG_VALUE"


# Java and Kotlin declare different classes for one interface, so one package for both fails whichever target is generated.
@pytest.mark.parametrize("target", ["java", "kotlin"])
def test_java_and_kotlin_need_two_packages(tmp_path, target):
    compiler = module(tmp_path, "java: {package: app.shop}\n  kotlin: {package: app.shop}")

    with pytest.raises(SemanticError, match=r"Java and Kotlin bindings would both declare their classes in app\.shop") as error:
        compiler.generate(target, tmp_path / target)

    assert error.value.code == "JVM_PACKAGE_CONFLICT"


# A record of a dependency whose models Java owns is the dependency's Java class, read by the Java codecs of the importing module.
def test_kotlin_uses_the_java_models_of_a_dependency(tmp_path):
    module(tmp_path / "catalog", "java: {package: app.catalog, include_prefix: app/catalog}\n  kotlin: {include_prefix: app/catalog}", "record Label { text: string; }", "catalog")
    dependencies = "dependencies:\n  catalog: {path: ../catalog/module.yaml}\n"
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {}", "import catalog.Label; interface Shelf +cpp { label(): Label; }", "shop", dependencies)
    compiler.generate("kotlin", tmp_path / "kotlin")

    binding = (tmp_path / "kotlin/kotlin/app/shop/kotlin/ShelfBinding.kt").read_text(encoding="utf-8")
    assert "fun `label`(): `app`.`catalog`.Label" in binding
    assert "return `app`.`catalog`.PolyGlueCodecs.readLabel(polyglueResult, 0, polyglueResultBytes)" in binding


# A module that declares both JVM targets checks the names of both, so a name that only Java rejects fails the Kotlin generation too.
def test_both_jvm_targets_check_their_names_whichever_is_generated(tmp_path):
    compiler = module(tmp_path, "java: {package: app.shop}\n  kotlin: {}", "interface Cart +cpp { native(): int32; }")

    with pytest.raises(SemanticError, match="Java identifier is a keyword: native") as error:
        compiler.generate("kotlin", tmp_path / "kotlin")

    assert error.value.code == "JAVA_NAME_COLLISION"
