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
    glue = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "public interface Dog : Animal {" in dog and "fun `legs`" not in dog
    assert "public fun cast(value: Named): Dog? = DogBinding.cast(value)" in dog
    assert "internal class Proxy(override val owner: polyglue.support.PolyGlueProvider) : Dog, polyglue.support.PolyGlueReference {" in binding
    assert "override fun `legs`(): kotlin.Int {" in binding and "override fun `name`(): kotlin.String {" in binding
    assert "nativeInvoke(owner.borrow(), 2, polyglueInput" in binding
    assert "if (status == polyglue.support.PolyGlueStatus.IncompatibleContract.code) {" in binding

    # A base binding hands a Kotlin object to the most derived interface it implements, so its provider advertises every view.
    assert named.index("if (value is Dog) {\n            return DogBinding.lend(value, lent)") < named.index("if (value is Animal) {\n            return AnimalBinding.lend(value, lent)")
    assert "if (value is polyglue.support.PolyGlueReference) {\n            return value.owner.transfer()" in named

    # The provider table embeds each base table, and the inherited operations use their own indices after the declared ones.
    assert "{ {POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_animal_table)}, { {POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_named_table)}, providePolyglueZooInterfaceDogPolyglueZooCallNamedName, }, providePolyglueZooInterfaceDogPolyglueZooCallAnimalLegs, }," in glue
    assert "return provider->call(2, input, output" in glue
    assert "case 2:\n            return polyglue_jni::Values::statusWord(JniBridge::consume_polyglue_zoo_call_named_name(" in glue
    assert "Java_app_zoo_DogBinding_nativeSupports" in glue and "polyglue_provider_supports(token, polyglue_zoo_interface_dog_contract(), sizeof(polyglue_zoo_interface_dog_table))" in glue
    assert "Java_app_zoo_NamedBinding_nativeSupports" not in glue


def test_kotlin_cannot_implement_a_derived_interface_whose_base_it_only_calls(tmp_path):
    with pytest.raises(SemanticError, match="Kotlin can implement Child only when it can also implement every interface it inherits"):
        module(tmp_path, "interface Base +cpp { id(): int32; } interface Child : Base +kotlin { run(): void; }").generate("kotlin", tmp_path / "out")
