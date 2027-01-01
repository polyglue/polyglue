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


# When a module declares both JVM targets, Java declares the models and Kotlin declares only its own interfaces, which use the Java classes.
def test_java_owns_the_models_and_kotlin_uses_them(tmp_path):
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {}")
    compiler.generate("java", tmp_path / "java")
    compiler.generate("kotlin", tmp_path / "kotlin")
    kotlin = tmp_path / "kotlin/kotlin/app/shop/kotlin"

    assert sorted(path.relative_to(kotlin).as_posix() for path in kotlin.rglob("*.kt")) == ["Cart.kt"]
    assert (tmp_path / "java/java/app/shop/Item.java").is_file()

    cart = (kotlin / "Cart.kt").read_text(encoding="utf-8")
    assert "import app.shop.Item\nimport app.shop.Size\nimport app.shop.Storage\n" in cart
    assert "    fun add(item: Item): Item\n" in cart and "    suspend fun checkout(): Item\n" in cart


# A module that gives the models to Kotlin has them in both languages, and JNI finds the class of each.
def test_kotlin_owns_its_models_when_the_yaml_chooses_it(tmp_path):
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {model_source: kotlin}")
    compiler.generate("java", tmp_path / "java")
    compiler.generate("kotlin", tmp_path / "kotlin")

    assert (tmp_path / "kotlin/kotlin/app/shop/kotlin/Item.kt").is_file()
    assert 'Names<"app/shop/kotlin/Item", ' in (tmp_path / "kotlin/bridge/jni/kotlin/shop/module-types.hpp").read_text(encoding="utf-8")
    assert 'Names<"app/shop/Item", ' in (tmp_path / "java/bridge/jni/java/shop/module-types.hpp").read_text(encoding="utf-8")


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
    module(tmp_path / "catalog", "java: {package: app.catalog}\n  kotlin: {}", "record Label { text: string; }", "catalog")
    dependencies = "dependencies:\n  catalog: {path: ../catalog/module.yaml}\n"
    compiler = module(tmp_path / "shop", "java: {package: app.shop}\n  kotlin: {}", "import catalog.Label; interface Shelf +cpp { label(): Label; }", "shop", dependencies)
    compiler.generate("kotlin", tmp_path / "kotlin")

    shelf = (tmp_path / "kotlin/kotlin/app/shop/kotlin/Shelf.kt").read_text(encoding="utf-8")
    assert "import app.catalog.Label\n" in shelf and "    fun label(): Label\n" in shelf
    includes = (tmp_path / "kotlin/bridge/jni/kotlin/shop/Shelf.cpp").read_text(encoding="utf-8")
    assert "#include <bridge/jni/kotlin/catalog/module-types.hpp>\n" in includes and "#include <bridge/common/catalog/module-types.hpp>\n" in includes


# A module that declares both JVM targets checks the names of both, so a name that only Java rejects fails the Kotlin generation too.
def test_both_jvm_targets_check_their_names_whichever_is_generated(tmp_path):
    compiler = module(tmp_path, "java: {package: app.shop}\n  kotlin: {}", "interface Cart +cpp { native(): int32; }")

    with pytest.raises(SemanticError, match="Java identifier is a keyword: Cart.native") as error:
        compiler.generate("kotlin", tmp_path / "kotlin")

    assert error.value.code == "JAVA_NAME_COLLISION"
