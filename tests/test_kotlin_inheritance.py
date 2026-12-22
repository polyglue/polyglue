import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = "interface Named { name(): string; } interface Animal : Named { legs(): int32; } interface Dog : Animal { bark(times: int32): string; } interface Shelter +cpp { static create(): Shelter; describe(animal: Animal): string; admit(name: string): Named; }"


def module(tmp_path, source: str) -> Compiler:
    (tmp_path / "zoo.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: zoo}\nsources: [zoo.idl]\ntargets:\n  kotlin: {package: app.zoo}\n", encoding="utf-8")
    return Compiler.from_file(tmp_path / "module.yaml")


def test_kotlin_interfaces_inherit_natively_and_reach_every_inherited_operation(tmp_path):
    output = tmp_path / "out"
    module(tmp_path, SOURCE).generate("kotlin", output)
    directory = output / "kotlin/app/zoo"
    dog = (directory / "Dog.kt").read_text(encoding="utf-8")
    binding = (directory / "DogBinding.kt").read_text(encoding="utf-8")
    named = (directory / "NamedBinding.kt").read_text(encoding="utf-8")
    glue = (output / "zoo-kotlin.cpp").read_text(encoding="utf-8")

    # A derived interface binds itself by default, so a Kotlin dog lent as a base of any module keeps its derived view.
    assert "public interface Dog : Animal, polyglue.support.PolyGlueInherited {" in dog and "fun `legs`" not in dog
    assert "override fun polyglueProvide(binding: polyglue.support.PolyGlueBinding): kotlin.Unit = DogBinding.provide(this, binding)" in dog
    assert "public fun cast(value: Named): Dog? = DogBinding.cast(value)" in dog
    assert "internal class Proxy(private val storedOwner: polyglue.support.PolyGlueProvider) : Dog, polyglue.support.PolyGlueReference {" in binding
    assert "override fun `legs`(): kotlin.Int {" in binding and "override fun `name`(): kotlin.String {" in binding
    assert "nativeInvoke(storedOwner.borrow(), 2, polyglueInput" in binding
    assert "if (status == polyglue.support.PolyGlueStatus.IncompatibleContract.code) {" in binding

    # A base binding hands a Kotlin object to the most derived interface it implements, so its provider advertises every view.
    assert "if (value !is polyglue.support.PolyGlueInherited) {\n            return bind(value, context)\n        }" in named and "val provider = provide(value, polyglue.support.kotlin.ServiceRegistry.context)" in named
    assert "if (value is polyglue.support.PolyGlueReference) {\n            return polyglue.support.PolyGlueProvider.retain(value.polyglueOwner().borrow(), 0).transfer()" in named

    # The provider table embeds each base table, and the inherited operations use their own indices after the declared ones.
    assert "{ {::polyglue::abi::abiVersion, sizeof(zoo_animal_table)}, { {::polyglue::abi::abiVersion, sizeof(zoo_named_table)}, provideZooDogZooNamedName, }, provideZooDogZooAnimalLegs, }," in glue
    assert "return provider->call(2, input, output" in glue
    assert "case 2:\n            return polyglue::jni::Values::statusWord(JniBridge::consume_zoo_named_name(" in glue
    assert "Java_app_zoo_DogBinding_nativeSupports" in glue and "polyglue_provider_supports(token, zoo_dog_contract(), sizeof(zoo_dog_table), nullptr)" in glue
    assert "Java_app_zoo_NamedBinding_nativeSupports" not in glue


def test_kotlin_cannot_implement_a_derived_interface_whose_base_it_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Kotlin can implement Child only when it can also implement every interface it inherits"):
        module(tmp_path, "interface Base +cpp { id(): int32; } interface Child : Base +kotlin { run(): void; }").generate("kotlin", tmp_path / "out")
