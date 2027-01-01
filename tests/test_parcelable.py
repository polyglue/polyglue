import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.source_config import load_source_config

SOURCE = """
record Author { name: string; }
variant Cover { None; Url: string; Raw: bytes; }
record Book { id: int64; author: Author; tags: list<string>; cover: Cover; }
record Point { x: int32; y: int32; }
"""


def compiler(tmp_path, source: str, targets: str) -> Compiler:
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_records_stay_plain_by_default(tmp_path):
    compiler(tmp_path, SOURCE, "kotlin: {package: app.shop}, java: {package: app.model}").generate("java", tmp_path / "java")
    compiler(tmp_path, SOURCE, "kotlin: {package: app.shop}").generate("kotlin", tmp_path / "kotlin")

    for output, suffix in (("java", ".java"), ("kotlin", ".kt")):
        sources = list((tmp_path / output).rglob(f"*{suffix}"))
        assert sources and not [path for path in sources if "arcelable" in path.read_text(encoding="utf-8")]


@pytest.mark.parametrize(
    ("target", "source", "code", "message"),
    [
        ("kotlin", "interface Store { count(): int32; } record Shelf { store: Store; }", "PARCELABLE_FIELD", "Shelf.store holds a live object"),
        ("kotlin", "callback Done(): void; record Task { name: string; done: Done; } record Plan { tasks: list<Task>; }", "PARCELABLE_FIELD", "holds a live object"),
        ("java", "variant Media { Text: string; Raw: DataRef; }", "PARCELABLE_FIELD", "Media.[Rr]aw holds a live object.*without targets.java.parcelable"),
        ("kotlin", "record Creator { name: string; }", "KOTLIN_NAME_COLLISION", "Creator is also a type of android.os.Parcelable.*@kotlin.name"),
        ("java", "enum Creator { Person = 1 }", "JAVA_NAME_COLLISION", "Creator is also a type of android.os.Parcelable.*@java.name"),
        ("java", "record Note { describeContents: int32; }", "JAVA_NAME_COLLISION", "Note.describeContents. Rename it with @java.name"),
    ],
)
def test_values_that_a_parcel_cannot_hold_fail_with_their_name(tmp_path, target, source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        compiler(tmp_path, source, f"{target}: {{package: app.shop, parcelable: true}}").validate(target)

    assert raised.value.code == code


@pytest.mark.parametrize(
    ("targets", "code", "message"),
    [("kotlin: {parcelable: 1}", "CONFIG_TYPE", "targets.kotlin.parcelable must be true or false"), ("java: {parcelable: 'yes'}", "CONFIG_TYPE", "targets.java.parcelable must be true or false"), ("java: {}, kotlin: {parcelable: true}", "CONFIG_VALUE", "Set targets.java.parcelable instead")],
)
def test_the_setting_is_a_boolean_on_the_language_that_declares_the_records(tmp_path, targets, code, message):
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets: {{{targets}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError, match=message) as raised:
        load_source_config(config)

    assert raised.value.code == code
