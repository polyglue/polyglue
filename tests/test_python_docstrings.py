import ast

import pytest

from polyglue.comment_text import docstring_lines
from polyglue.compiler import Compiler

SOURCE = r'''
/// A path C:\new\x41 and """ inside.
/// The second line "
record Item {
    /// The id.
    id: int64;
}

/// A choice.
variant Shape {
    /// A circle "
    circle: float64;
    none;
}

/// Ends with a backslash \
interface Cart +cpp {
    /// Makes a """cart"""
    static create(): Cart;
    /// Adds one.
    add(item: Item): int32;
    clear(): void;
}
'''


@pytest.mark.parametrize("text", ["plain", 'ends with "', 'ends with ""', '"""', '""""', "\\", '\\"', '\\"""', "\\N{DASH} \\x41 \\u0041", "first\nsecond\\", 'first\nsecond"""'])
def test_a_docstring_reads_back_as_the_text_of_the_idl(text):
    assert ast.literal_eval("\n".join(docstring_lines(text))).strip("\n") == text


def test_the_documentation_of_the_idl_becomes_docstrings(tmp_path):
    (tmp_path / "shop.idl").write_text(SOURCE, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: shop}\nsources: [shop.idl]\ntargets: {python: {}}\n", encoding="utf-8")
    compiler = Compiler.from_file(tmp_path / "module.yaml")
    compiler.copy_support()
    compiler.generate("python", tmp_path / "generated")
    documented = {}

    for name in ("item", "shape", "cart"):
        text = (tmp_path / "generated" / "python" / "shop" / f"{name}.py").read_text(encoding="utf-8")
        nodes = (node for node in ast.walk(ast.parse(text)) if isinstance(node, ast.ClassDef | ast.FunctionDef))
        documented |= {node.name: ast.get_docstring(node) for node in nodes}
        assert name != "item" or "    # The id.\n    id: int\n" in text

    assert documented == {"Item": 'A path C:\\new\\x41 and """ inside.\nThe second line "', "Shape": "A choice.", "ShapeCircle": 'A circle "', "ShapeNone": None, "Cart": "Ends with a backslash \\", "create": 'Makes a """cart"""', "add": "Adds one.", "clear": None}
