import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


# A project can have hundreds of declarations, so an error about one name leads to its line.
@pytest.mark.parametrize(
    ("target", "source", "line"),
    [
        ("csharp", "enum Size { Small = 1 }\nrecord Shop { id: int32; }", 2),
        ("csharp", "enum Size { Small = 1 }\nrecord Size2 {\n    id: int32;\n    equals: bool;\n}", 4),
        ("csharp", "interface Desk +cpp {\n    open(): void;\n    toString(): string;\n}", 3),
        ("java", "record Channel {\n    id: int32;\n    notify: bool;\n}", 3),
        ("java", "interface Desk +cpp {\n    open(id: int32): void;\n    move(native: int32): void;\n}", 3),
        ("kotlin", "interface Desk +cpp {\n    open(id: int32): void;\n    wait(): void;\n}", 3),
        ("python", "interface Files +cpp {\n    open(id: int32): void;\n    move(from: string): void;\n}", 3),
        ("dart", "enum Size {\n    Small = 1,\n    Values = 2\n}", 3),
        ("dart", "interface Files +cpp {\n    open(id: int32): void;\n    move(in: string): void;\n}", 3),
        ("swift", "enum Size { Small = 1 }\nrecord Size2 { id: int32; }\nrecord PolyGlue { id: int32; }", 3),
        ("objc", "interface Desk +cpp {\n    open(): void;\n    copyName(): string;\n}", 3),
        ("objc", "interface Mode {\n    const Small: int32 = 1;\n    const Yes: int32 = 2;\n}", 3),
        ("wasm", "interface Desk +cpp {\n    open(): void;\n    move(new: int32): void;\n}", 3),
        ("wasm", "record Size { id: int32; }\nrecord PolyGlueData { id: int32; }", 2),
    ],
)
def test_an_error_about_a_name_has_its_place_in_the_idl(tmp_path, target, source, line):
    (tmp_path / "shop.idl").write_text(source, encoding="utf-8")
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [shop.idl]\ntargets: {{cpp: {{}}, {target}: {{}}}}\n", encoding="utf-8")

    with pytest.raises(SemanticError) as raised:
        Compiler.from_file(config).generate(target, tmp_path / "out")

    assert (raised.value.span.source_name.endswith("shop.idl"), raised.value.span.line) == (True, line)
